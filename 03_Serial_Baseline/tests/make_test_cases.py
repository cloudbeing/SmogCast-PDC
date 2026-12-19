"""Build tiny synthetic datasets whose correct answer is known exactly, in the
same file format as the instructor's generator. Usage: python3 make_test_cases.py OUTDIR"""
import json, os, sys

def write_case(root, name, R, C, init_fn, forcing_fn, hours=2):
    d = os.path.join(root, name); os.makedirs(d, exist_ok=True)
    with open(f"{d}/initial_conditions.csv", "w") as f:
        f.write("row,col,pm25_ug_m3\n")
        for i in range(R):
            for j in range(C):
                f.write(f"{i},{j},{init_fn(i, j)}\n")
    with open(f"{d}/hourly_forcing.csv", "w") as f:
        f.write("hour,row,col,emission_ug_m3_h,wind_u_m_s,wind_v_m_s,temperature_c,relative_humidity_pct\n")
        for h in range(hours):
            for i in range(R):
                for j in range(C):
                    e, u, v = forcing_fn(h, i, j)
                    f.write(f"{h},{i},{j},{e},{u},{v},25,60\n")
    json.dump({"rows": R, "columns": C, "simulation_hours": hours}, open(f"{d}/metadata.json", "w"))

root = sys.argv[1]
# 1. uniform field, no wind/emission/decay: must stay exactly uniform
write_case(root, "uniform", 16, 16, lambda i, j: 80.0, lambda h, i, j: (0, 0, 0))
# 2. pure decay: C(n) = C0 * (1 - lambda*dt)^n
write_case(root, "decay", 16, 16, lambda i, j: 100.0, lambda h, i, j: (0, 0, 0))
# 3. diffusion only, closed boundaries: total mass is conserved
write_case(root, "diffusion_mass", 21, 21, lambda i, j: 500.0 if (i, j) == (10, 10) else 0.0,
           lambda h, i, j: (0, 0, 0))
# 4. pure emission: C(n) = C0 + E * hours (no decay)
write_case(root, "emission", 16, 16, lambda i, j: 10.0, lambda h, i, j: (36.0, 0, 0))
# 5. wind to the east carries a blob east, never west
write_case(root, "advection_east", 20, 40, lambda i, j: 200.0 if 8 <= i <= 11 and 8 <= j <= 11 else 0.0,
           lambda h, i, j: (0, 3.0, 0))
