# SmogCast serial baseline. Typical use:
#   make            build ./serial
#   make data       generate tier S and M datasets with the instructor's generator
#   make run        run tier S (output/tier_S)
#   make run-M      run tier M (output/tier_M)
#   make test       full verification suite
#   make bench      5 timed runs per tier -> results/
CXX      ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra

serial: src/serial.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

data:
	cd dataset && [ -d data_S ] || python3 make_tier.py 120 120 data_S
	cd dataset && [ -d data_M ] || python3 make_tier.py 480 480 data_M

run: serial
	./serial smogcast.cfg | tee output/tier_S/run_log.txt

run-M: serial data
	mkdir -p output/tier_M && ./serial smogcast_M.cfg | tee output/tier_M/run_log.txt

test: serial
	bash tests/run_tests.sh

bench: serial data
	bash bench/benchmark.sh 5

clean:
	rm -f serial gmon.out
	rm -rf tests/work

.PHONY: data run run-M test bench clean
