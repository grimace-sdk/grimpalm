TOOLCHAIN = $(CURDIR)/cmake/toolchain.cmake
PYTHON ?= python3
DEVICE ?= t3
LLVM_ROOT ?= $(GRIMPALM_LLVM_ROOT)
llvm = $(if $(LLVM_ROOT),-DGRIMPALM_LLVM_ROOT=$(LLVM_ROOT))

.PHONY: check examples check-tools check-launcher check-examples launcher clean

check: check-tools check-launcher examples check-examples

examples:
	cmake -S examples -B build/examples-$(DEVICE) -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN) -DGRIMPALM_DEVICE=$(DEVICE) $(llvm)
	cmake --build build/examples-$(DEVICE)

check-tools:
	$(PYTHON) -m unittest tests.test_tools

check-launcher:
	$(PYTHON) tools/asm68k.py --check runtime/m68k/launcher.s runtime/m68k/launcher.bin
	$(PYTHON) tools/asm68k.py --check runtime/m68k/launcher_reset.s runtime/m68k/launcher_reset.bin
	$(PYTHON) tools/asm68k.py --check runtime/m68k/launcher_panel.s runtime/m68k/launcher_panel.bin

check-examples: examples
	for prc in build/examples-$(DEVICE)/*.prc; do $(PYTHON) tools/prc.py check $$prc || exit 1; done
	if $(PYTHON) -c "import unicorn" 2>/dev/null; then \
		for prc in build/examples-$(DEVICE)/*.prc; do \
			for area in pins palmone none; do $(PYTHON) tests/fakepalm.py --input-area $$area $$prc || exit 1; done; \
		done; \
	else echo "unicorn is not installed: not running the examples against tests/fakepalm.py"; fi

launcher:
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher.s runtime/m68k/launcher.bin
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher_reset.s runtime/m68k/launcher_reset.bin
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher_panel.s runtime/m68k/launcher_panel.bin

clean:
	rm -rf build
