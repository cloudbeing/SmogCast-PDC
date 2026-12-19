// SmogCast - Phase 1 serial baseline (CC425 PDC, Fall 2026)
//
// 48-hour PM2.5 forecast on a 2D grid using the instructor's discrete update:
//
//   C[i][j]^(n+1) = C[i][j]^n + dt * ( K*(C[i+1][j]+C[i-1][j]+C[i][j+1]+C[i][j-1]-4C[i][j])/dx^2
//                                      - A[i][j] - lambda*C[i][j] + S[i][j] )
//
// where A is first-order upwind advection. The program reads current_grid and
// writes next_grid (double buffering), then swaps the two after every step.
// After each simulated hour it reduces the field to district means/maxima,
// population-weighted exposure, threshold counts and the top-20 hotspots.
//
// Build:  g++ -O2 -std=c++17 -o serial src/serial.cpp
// Run:    ./serial smogcast.cfg
//
// Every modelling choice the instructor has not fixed is a stated assumption,
// listed in 01_Problem_Analysis.pdf and in the README.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using std::string;
using std::vector;
using Clock = std::chrono::steady_clock;

static double seconds_since(Clock::time_point t0) {
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

// ---------------------------------------------------------------------------
// Configuration (key = value file; '#' starts a comment)
// ---------------------------------------------------------------------------
struct Config {
    string data_dir = "dataset/data_S";
    string output_dir = "output";
    double domain_km = 120.0;      // region is 120 km x 120 km (CCP statement)
    double K = 50.0;               // diffusion coefficient, m^2/s (CCP statement)
    double lambda = 1.0e-5;        // decay rate, 1/s  (ASSUMPTION: ~28 h lifetime)
    double umax = 3.0, vmax = 3.0; // wind bounds used for the stability limit, m/s
    double cfl = 0.9;              // safety factor in the stability limit
    double east_inflow = 120.0;    // PM2.5 entering across the eastern edge (ASSUMPTION);
                                   // a negative value means zero-gradient there too
    int hours = 48;
    int district_rows = 3, district_cols = 3;   // 9-district mask (ASSUMPTION: 3x3 blocks)
    vector<double> thresholds = {150.0, 250.0}; // client thresholds, ug/m^3
    int top_k = 20;
    bool write_outputs = true;
};

static Config read_config(const string& path) {
    Config c;
    std::ifstream in(path);
    if (!in) { std::cerr << "cannot open config " << path << "\n"; std::exit(1); }
    string line;
    while (std::getline(in, line)) {
        auto hash = line.find('#');
        if (hash != string::npos) line = line.substr(0, hash);
        auto eq = line.find('=');
        if (eq == string::npos) continue;
        auto trim = [](string s) {
            size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == string::npos ? string() : s.substr(a, b - a + 1);
        };
        string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (k == "data_dir") c.data_dir = v;
        else if (k == "output_dir") c.output_dir = v;
        else if (k == "domain_km") c.domain_km = std::stod(v);
        else if (k == "K") c.K = std::stod(v);
        else if (k == "lambda") c.lambda = std::stod(v);
        else if (k == "umax") c.umax = std::stod(v);
        else if (k == "vmax") c.vmax = std::stod(v);
        else if (k == "cfl") c.cfl = std::stod(v);
        else if (k == "east_inflow") c.east_inflow = std::stod(v);
        else if (k == "hours") c.hours = std::stoi(v);
        else if (k == "district_rows") c.district_rows = std::stoi(v);
        else if (k == "district_cols") c.district_cols = std::stoi(v);
        else if (k == "top_k") c.top_k = std::stoi(v);
        else if (k == "write_outputs") c.write_outputs = (v == "1" || v == "true");
        else if (k == "thresholds") {
            c.thresholds.clear();
            std::stringstream ss(v); string t;
            while (std::getline(ss, t, ',')) c.thresholds.push_back(std::stod(t));
        } else std::cerr << "warning: unknown config key '" << k << "'\n";
    }
    return c;
}

// Read "rows" and "columns" from metadata.json without a JSON library.
static int json_int(const string& text, const string& key) {
    auto p = text.find("\"" + key + "\"");
    if (p == string::npos) { std::cerr << "metadata missing " << key << "\n"; std::exit(1); }
    p = text.find(':', p);
    return std::atoi(text.c_str() + p + 1);
}

// ---------------------------------------------------------------------------
// Grid storage: one flat array with a one-cell ghost (halo) ring.
// Interior cell (i, j), 0 <= i < R, 0 <= j < C, lives at index (i+1)*W + (j+1).
// ---------------------------------------------------------------------------
struct Grid {
    int R, C, W;            // interior rows, cols, padded width (C + 2)
    vector<double> a;
    Grid(int r, int c) : R(r), C(c), W(c + 2), a((size_t)(r + 2) * (c + 2), 0.0) {}
    double& at(int i, int j) { return a[(size_t)(i + 1) * W + (j + 1)]; }
    double at(int i, int j) const { return a[(size_t)(i + 1) * W + (j + 1)]; }
};

// Hourly forcing for every interior cell (row-major, no ghosts).
struct Forcing {
    vector<double> u, v, s;     // wind (m/s) and emission (ug/m^3 per SECOND)
    double temperature = 0, humidity = 0;
};

// Streaming reader for hourly_forcing.csv: the file is sorted by hour, so we
// read one hour at a time and never hold all 48 hours in memory.
class ForcingReader {
public:
    ForcingReader(const string& path, int R, int C) : R_(R), C_(C) {
        f_ = std::fopen(path.c_str(), "r");
        if (!f_) { std::cerr << "cannot open " << path << "\n"; std::exit(1); }
        char buf[512];
        if (!std::fgets(buf, sizeof buf, f_)) { std::cerr << "empty forcing file\n"; std::exit(1); }
    }
    ~ForcingReader() { if (f_) std::fclose(f_); }

    void read_hour(int hour, Forcing& F) {
        size_t n = (size_t)R_ * C_;
        F.u.assign(n, 0.0); F.v.assign(n, 0.0); F.s.assign(n, 0.0);
        char buf[512];
        for (size_t k = 0; k < n; ++k) {
            if (!std::fgets(buf, sizeof buf, f_)) { std::cerr << "forcing file ended early\n"; std::exit(1); }
            char* p = buf;
            int h = (int)std::strtol(p, &p, 10); ++p;
            int i = (int)std::strtol(p, &p, 10); ++p;
            int j = (int)std::strtol(p, &p, 10); ++p;
            double e = std::strtod(p, &p); ++p;
            double u = std::strtod(p, &p); ++p;
            double v = std::strtod(p, &p); ++p;
            double t = std::strtod(p, &p); ++p;
            double rh = std::strtod(p, &p);
            if (h != hour || i < 0 || i >= R_ || j < 0 || j >= C_) {
                std::cerr << "unexpected forcing record (hour " << h << ", cell " << i << "," << j
                          << ") while reading hour " << hour << "\n";
                std::exit(1);
            }
            size_t idx = (size_t)i * C_ + j;
            F.u[idx] = u; F.v[idx] = v;
            F.s[idx] = e / 3600.0;   // ug/m^3/h  ->  ug/m^3/s
            F.temperature = t; F.humidity = rh;
        }
    }
private:
    FILE* f_ = nullptr;
    int R_, C_;
};

static Grid read_initial(const string& path, int R, int C) {
    Grid g(R, C);
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) { std::cerr << "cannot open " << path << "\n"; std::exit(1); }
    char buf[256];
    if (!std::fgets(buf, sizeof buf, f)) { std::cerr << "empty initial file\n"; std::exit(1); }
    size_t count = 0;
    while (std::fgets(buf, sizeof buf, f)) {
        char* p = buf;
        int i = (int)std::strtol(p, &p, 10); ++p;
        int j = (int)std::strtol(p, &p, 10); ++p;
        double c = std::strtod(p, &p);
        if (i < 0 || i >= R || j < 0 || j >= C) { std::cerr << "bad cell in initial file\n"; std::exit(1); }
        g.at(i, j) = c;
        ++count;
    }
    std::fclose(f);
    if (count != (size_t)R * C) { std::cerr << "initial file has " << count << " cells, expected " << (size_t)R * C << "\n"; std::exit(1); }
    return g;
}

// ---------------------------------------------------------------------------
// Boundary conditions: fill the ghost ring of the grid that will be READ.
//   north, south, west: zero-gradient (ghost = nearest interior cell), so
//                       pollution can leave freely and nothing artificial enters.
//   east:               fixed inflow concentration (crop-burning smog), unless
//                       east_inflow < 0, in which case zero-gradient as well.
// Corners are never read by a 5-point stencil, so they are left alone.
// ---------------------------------------------------------------------------
static void apply_boundaries(Grid& g, double east_inflow) {
    const int R = g.R, C = g.C;
    for (int j = 0; j < C; ++j) {
        g.at(-1, j) = g.at(0, j);
        g.at(R, j) = g.at(R - 1, j);
    }
    for (int i = 0; i < R; ++i) {
        g.at(i, -1) = g.at(i, 0);
        g.at(i, C) = (east_inflow >= 0.0) ? east_inflow : g.at(i, C - 1);
    }
}

// ---------------------------------------------------------------------------
// One time step: read cur, write nxt. No cell writes anything another cell
// reads in the same step, which is why every cell update is independent.
//   j (column) is the x direction (east positive),  u is the x wind
//   i (row)    is the y direction,                   v is the y wind
// ---------------------------------------------------------------------------
static void stencil_step(const Grid& cur, Grid& nxt, const Forcing& F,
                         double dt, double dx, double K, double lambda) {
    const int R = cur.R, C = cur.C, W = cur.W;
    const double inv_dx = 1.0 / dx, k_dx2 = K / (dx * dx);
    const double* c = cur.a.data();
    double* n = nxt.a.data();
    for (int i = 0; i < R; ++i) {
        const double* u = &F.u[(size_t)i * C];
        const double* v = &F.v[(size_t)i * C];
        const double* s = &F.s[(size_t)i * C];
        for (int j = 0; j < C; ++j) {
            size_t p = (size_t)(i + 1) * W + (j + 1);
            double cc = c[p];
            double cn = c[p - W], cs = c[p + W], cw = c[p - 1], ce = c[p + 1];
            double diffusion = k_dx2 * (cs + cn + ce + cw - 4.0 * cc);
            // first-order upwind: take the difference from the side the wind comes from
            double adv_x = (u[j] > 0.0) ? u[j] * (cc - cw) * inv_dx : u[j] * (ce - cc) * inv_dx;
            double adv_y = (v[j] > 0.0) ? v[j] * (cc - cn) * inv_dx : v[j] * (cs - cc) * inv_dx;
            n[p] = cc + dt * (diffusion - (adv_x + adv_y) - lambda * cc + s[j]);
        }
    }
}

// ---------------------------------------------------------------------------
// Hourly reductions
// ---------------------------------------------------------------------------
struct HourStats {
    vector<double> dmean, dmax;
    double domain_mean = 0, domain_max = 0, pop_exposure = 0, total = 0;
    vector<long> above;
    vector<std::pair<double, int>> top;   // (value, flat interior index)
};

static HourStats reduce(const Grid& g, const vector<double>& pop, double pop_sum,
                        const vector<int>& district, int ndist,
                        const vector<double>& thresholds, int top_k) {
    const int R = g.R, C = g.C;
    HourStats h;
    h.dmean.assign(ndist, 0.0);
    h.dmax.assign(ndist, -1e300);
    vector<long> dcount(ndist, 0);
    h.above.assign(thresholds.size(), 0);
    double sum = 0, wsum = 0, mx = -1e300;
    vector<std::pair<double, int>> all;
    all.reserve((size_t)R * C);
    for (int i = 0; i < R; ++i)
        for (int j = 0; j < C; ++j) {
            int k = i * C + j;
            double c = g.at(i, j);
            sum += c;
            wsum += pop[k] * c;
            mx = std::max(mx, c);
            int d = district[k];
            h.dmean[d] += c; dcount[d]++;
            h.dmax[d] = std::max(h.dmax[d], c);
            for (size_t t = 0; t < thresholds.size(); ++t)
                if (c > thresholds[t]) h.above[t]++;
            all.emplace_back(c, k);
        }
    for (int d = 0; d < ndist; ++d) h.dmean[d] /= (double)dcount[d];
    h.total = sum;
    h.domain_mean = sum / ((double)R * C);
    h.domain_max = mx;
    h.pop_exposure = wsum / pop_sum;
    // top-k: highest value first; ties broken by lower cell index (deterministic)
    int k = std::min<int>(top_k, (int)all.size());
    std::partial_sort(all.begin(), all.begin() + k, all.end(),
                      [](const std::pair<double, int>& a, const std::pair<double, int>& b) {
                          return a.first != b.first ? a.first > b.first : a.second < b.second;
                      });
    h.top.assign(all.begin(), all.begin() + k);
    return h;
}

int main(int argc, char** argv) {
    auto t_total = Clock::now();
    string cfg_path = argc > 1 ? argv[1] : "smogcast.cfg";
    Config cfg = read_config(cfg_path);

    // ---------------- input ----------------
    auto t_io = Clock::now();
    std::ifstream mf(cfg.data_dir + "/metadata.json");
    if (!mf) { std::cerr << "cannot open " << cfg.data_dir << "/metadata.json\n"; return 1; }
    string meta((std::istreambuf_iterator<char>(mf)), std::istreambuf_iterator<char>());
    const int R = json_int(meta, "rows"), C = json_int(meta, "columns");
    const int meta_hours = json_int(meta, "simulation_hours");
    if (cfg.hours > meta_hours) { std::cerr << "config asks for more hours than the dataset has\n"; return 1; }
    Grid cur = read_initial(cfg.data_dir + "/initial_conditions.csv", R, C);
    Grid nxt(R, C);
    double read_time = seconds_since(t_io);

    // ---------------- grid spacing and stable time step ----------------
    const double dx = cfg.domain_km * 1000.0 / C;   // square cells (ASSUMPTION for non-square grids)
    const double dt_max = cfg.cfl / ((cfg.umax + cfg.vmax) / dx + 4.0 * cfg.K / (dx * dx));
    const int steps_per_hour = (int)std::ceil(3600.0 / dt_max);   // round dt DOWN to fit the hour
    const double dt = 3600.0 / steps_per_hour;

    // ---------------- district mask and population weights ----------------
    // ASSUMPTION: the generator supplied with the course has no district mask or
    // population grid, so we use 3x3 equal blocks and a smooth population density
    // peaked over the city centre (documented in the README).
    vector<int> district((size_t)R * C);
    vector<double> pop((size_t)R * C);
    double pop_sum = 0;
    for (int i = 0; i < R; ++i)
        for (int j = 0; j < C; ++j) {
            int di = std::min(cfg.district_rows - 1, i * cfg.district_rows / R);
            int dj = std::min(cfg.district_cols - 1, j * cfg.district_cols / C);
            district[(size_t)i * C + j] = di * cfg.district_cols + dj;
            double y = (i + 0.5) / R - 0.5, x = (j + 0.5) / C - 0.5;
            double p = 0.1 + std::exp(-(x * x + y * y) / (2 * 0.15 * 0.15));
            pop[(size_t)i * C + j] = p;
            pop_sum += p;
        }
    const int ndist = cfg.district_rows * cfg.district_cols;

    std::printf("SmogCast serial baseline\n");
    std::printf("grid %d x %d, dx = %.1f m, dt = %.4f s, %d steps/hour, %d steps total\n",
                R, C, dx, dt, steps_per_hour, steps_per_hour * cfg.hours);

    // ---------------- output files ----------------
    FILE *fsum = nullptr, *fdist = nullptr, *fhot = nullptr;
    if (cfg.write_outputs) {
        std::error_code ec;  // portable (Linux and Windows), no shell call
        std::filesystem::create_directories(cfg.output_dir, ec);
        if (ec) { std::cerr << "cannot create output dir\n"; return 1; }
        fsum = std::fopen((cfg.output_dir + "/hourly_summary.csv").c_str(), "w");
        fdist = std::fopen((cfg.output_dir + "/hourly_district_stats.csv").c_str(), "w");
        fhot = std::fopen((cfg.output_dir + "/hourly_top_hotspots.csv").c_str(), "w");
        std::fprintf(fsum, "hour,domain_mean,domain_max,pop_weighted_exposure,total_mass");
        for (double t : cfg.thresholds) std::fprintf(fsum, ",cells_above_%g", t);
        std::fprintf(fsum, "\n");
        std::fprintf(fdist, "hour,district,mean_pm25,max_pm25\n");
        std::fprintf(fhot, "hour,rank,row,col,pm25\n");
    }

    // ---------------- time loop ----------------
    double t_stencil = 0, t_reduce = 0, t_forcing = 0, t_write = 0;
    double max_wind_sum = 0;
    ForcingReader reader(cfg.data_dir + "/hourly_forcing.csv", R, C);
    Forcing F;
    for (int hour = 0; hour < cfg.hours; ++hour) {
        auto t0 = Clock::now();
        reader.read_hour(hour, F);
        for (size_t k = 0; k < F.u.size(); ++k)
            max_wind_sum = std::max(max_wind_sum, std::fabs(F.u[k]) + std::fabs(F.v[k]));
        t_forcing += seconds_since(t0);

        t0 = Clock::now();
        for (int s = 0; s < steps_per_hour; ++s) {
            apply_boundaries(cur, cfg.east_inflow);
            stencil_step(cur, nxt, F, dt, dx, cfg.K, cfg.lambda);
            std::swap(cur.a, nxt.a);          // O(1) pointer swap, no copy
        }
        t_stencil += seconds_since(t0);

        t0 = Clock::now();
        HourStats hs = reduce(cur, pop, pop_sum, district, ndist, cfg.thresholds, cfg.top_k);
        t_reduce += seconds_since(t0);

        t0 = Clock::now();
        if (cfg.write_outputs) {
            std::fprintf(fsum, "%d,%.6f,%.6f,%.6f,%.6e", hour + 1, hs.domain_mean, hs.domain_max,
                         hs.pop_exposure, hs.total);
            for (long a : hs.above) std::fprintf(fsum, ",%ld", a);
            std::fprintf(fsum, "\n");
            for (int d = 0; d < ndist; ++d)
                std::fprintf(fdist, "%d,%d,%.6f,%.6f\n", hour + 1, d + 1, hs.dmean[d], hs.dmax[d]);
            for (size_t r = 0; r < hs.top.size(); ++r)
                std::fprintf(fhot, "%d,%zu,%d,%d,%.6f\n", hour + 1, r + 1,
                             hs.top[r].second / C, hs.top[r].second % C, hs.top[r].first);
        }
        t_write += seconds_since(t0);
    }

    // ---------------- final field and checksum ----------------
    auto t0 = Clock::now();
    double checksum = 0, fmin = 1e300, fmax = -1e300;
    for (int i = 0; i < R; ++i)
        for (int j = 0; j < C; ++j) {
            double c = cur.at(i, j);
            checksum += c * (1.0 + ((i * 31 + j * 17) % 7));  // position-sensitive checksum
            fmin = std::min(fmin, c); fmax = std::max(fmax, c);
        }
    if (cfg.write_outputs) {
        std::fclose(fsum); std::fclose(fdist); std::fclose(fhot);
        FILE* ff = std::fopen((cfg.output_dir + "/final_pm25.csv").c_str(), "w");
        std::fprintf(ff, "row,col,pm25_ug_m3\n");
        for (int i = 0; i < R; ++i)
            for (int j = 0; j < C; ++j) std::fprintf(ff, "%d,%d,%.12e\n", i, j, cur.at(i, j));
        std::fclose(ff);
    }
    t_write += seconds_since(t0);
    double total = seconds_since(t_total);

    double stability = dt * ((max_wind_sum) / dx + 4.0 * cfg.K / (dx * dx));
    std::printf("observed max(|u|+|v|) = %.3f m/s, stability number = %.3f (must be <= 1)\n",
                max_wind_sum, stability);
    if (stability > 1.0) std::printf("WARNING: time step is unstable for the observed winds\n");
    std::printf("final field: min %.6f, max %.6f, checksum %.12e\n", fmin, fmax, checksum);
    std::printf("TIMING read_initial=%.6f read_forcing=%.6f stencil=%.6f reductions=%.6f "
                "write=%.6f compute=%.6f total=%.6f\n",
                read_time, t_forcing, t_stencil, t_reduce, t_write, t_stencil + t_reduce, total);
    double updates = (double)R * C * steps_per_hour * cfg.hours;
    std::printf("cell updates = %.4e, stencil throughput = %.2f Mcell-updates/s\n",
                updates, updates / t_stencil / 1e6);
    return 0;
}
