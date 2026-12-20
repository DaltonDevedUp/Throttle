bench/probe.exe: bench/probe.cpp
	x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Werror -static $< -o $@ -ld3d11

.PHONY: setup test
setup: throttle bench/cache.exe bench/smoke.exe bench/probe.exe bench/scene.exe
	bash scripts/runtime.sh
	bash scripts/driver.sh
	bash scripts/compiler-build.sh

throttle: Sources/main.swift
	swiftc -O $< -o $@

bench/smoke.exe: bench/smoke.cpp
	x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Werror -static $< -o $@

test: setup
	bash scripts/test.sh
	python3 scripts/cache-test.py

bench/scene.exe: bench/scene.cpp
	x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Werror -static $< -o $@ -ld3d11 -ld3dcompiler

.PHONY: frames
frames: setup
	python3 scripts/frames.py --run

.PHONY: game compare gpu
game: setup
	bash scripts/game.sh

compare: game
	python3 scripts/compare.py

gpu: setup
	python3 scripts/gpu.py

.PHONY: game11 check11
game11: game
	bash scripts/prepare11.sh

check11: game11
	python3 scripts/check11.py

.PHONY: desktop
desktop: game11
	bash scripts/desktop.sh

.PHONY: clean-build
clean-build:
	python3 scripts/clean-build.py

bench/cache.exe: bench/cache.cpp
	x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Werror -static $< -o $@ -ld3dcompiler

.PHONY: stress
stress: setup
	python3 scripts/stress.py

CPU_SRC = cpu/motion.c cpu/bounce.c cpu/score.c cpu/samples.c cpu/step.c cpu/nested.c cpu/recur.c cpu/preserve.c cpu/bridge.c cpu/oracle.c cpu/cases.h cpu/workload.h
.runtime/cpu/fixtures.h: $(CPU_SRC) cpu/extract.py cpu/fixtures.sh
	bash cpu/fixtures.sh

throttle-cpu: cpu/main.cpp cpu/translator.cpp cpu/hostcheck.S cpu/translator.h .runtime/cpu/fixtures.h
	clang++ -arch arm64 -std=c++17 -O3 -Wall -Wextra -Werror -I.runtime/cpu cpu/main.cpp cpu/translator.cpp cpu/hostcheck.S $(addprefix .runtime/cpu/,$(addsuffix .arm.o,motion bounce score samples step nested recur preserve bridge)) -o $@

.PHONY: cpu cpu-test
cpu: throttle-cpu
	./throttle-cpu

cpu-test: cpu throttle
	bash cpu/compare.sh

.PHONY: cpu-bench
cpu-bench: cpu-test
	python3 cpu/bench.py

.PHONY: cpu-wine
cpu-wine: .runtime/cpu/fixtures.h
	bash scripts/armwine.sh

.PHONY: cpu-pe
cpu-pe:
	bash scripts/arm-pe.sh

.PHONY: cpu-postinit
cpu-postinit: .runtime/cpu/fixtures.h
	bash scripts/postinit.sh build
	python3 qa/check_postinit_host.py

.PHONY: cpu-gate2-fixture
cpu-gate2-fixture:
	bash scripts/gate2.sh build
	python3 qa/check_gate2_host.py --absent-exit 83 --counterfactual
