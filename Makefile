TOOLCHAIN = $(CURDIR)/cmake/toolchain.cmake
PYTHON ?= python3
DEVICE ?= t3
LLVM_ROOT ?= $(GRIMPALM_LLVM_ROOT)
M68K_LLVM_ROOT ?= $(GRIMPALM_M68K_LLVM_ROOT)
M68K_DEVICE ?= m500
llvm = $(if $(LLVM_ROOT),-DGRIMPALM_LLVM_ROOT=$(LLVM_ROOT))

.PHONY: check examples examples-m68k check-tools check-launcher check-examples check-examples-m68k launcher clean

check: check-tools check-launcher examples check-examples check-examples-m68k

examples:
	cmake -S examples -B build/examples-$(DEVICE) -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN) -DGRIMPALM_DEVICE=$(DEVICE) $(llvm)
	cmake --build build/examples-$(DEVICE)

examples-m68k:
	cmake -S examples -B build/examples-$(M68K_DEVICE) -DCMAKE_TOOLCHAIN_FILE=$(TOOLCHAIN) -DGRIMPALM_ARCH=m68k \
		-DGRIMPALM_DEVICE=$(M68K_DEVICE) -DGRIMPALM_LLVM_ROOT=$(M68K_LLVM_ROOT)
	cmake --build build/examples-$(M68K_DEVICE)

check-tools:
	$(PYTHON) -m unittest tests.test_tools

check-check-examples-m68k:
	if [ -z "$(M68K_LLVM_ROOT)" ]; then echo "GRIMPALM_M68K_LLVM_ROOT is not set: not building the m68k examples"; else \
		$(MAKE) examples-m68k && \
		$(PYTHON) tools/check68000.py build/examples-$(M68K_DEVICE)/*.elf && \
		for prc in build/examples-$(M68K_DEVICE)/*.prc; do $(PYTHON) tools/prc.py check $$prc || exit 1; done && \
		if $(PYTHON) -c "import unicorn" 2>/dev/null; then \
			for prc in build/examples-$(M68K_DEVICE)/*.prc; do \
				$(PYTHON) tests/fakepalm.py --rom-version 0x04003000 --input-area none $$prc || exit 1; \
			done; \
		else echo "unicorn is not installed: not running the m68k examples against tests/fakepalm.py"; fi; \
	fi

launcher:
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

check-examples-m68k:
	if [ -z "$(M68K_LLVM_ROOT)" ]; then echo "GRIMPALM_M68K_LLVM_ROOT is not set: not building the m68k examples"; else \
		$(MAKE) examples-m68k && \
		$(PYTHON) tools/check68000.py build/examples-$(M68K_DEVICE)/*.elf && \
		for prc in build/examples-$(M68K_DEVICE)/*.prc; do $(PYTHON) tools/prc.py check $$prc || exit 1; done && \
		if $(PYTHON) -c "import unicorn" 2>/dev/null; then \
			for prc in build/examples-$(M68K_DEVICE)/*.prc; do \
				$(PYTHON) tests/fakepalm.py --rom-version 0x04003000 --input-area none $$prc || exit 1; \
			done; \
		else echo "unicorn is not installed: not running the m68k examples against tests/fakepalm.py"; fi; \
	fi

launcher:
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher.s runtime/m68k/launcher.bin
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher_reset.s runtime/m68k/launcher_reset.bin
	$(PYTHON) tools/asm68k.py runtime/m68k/launcher_panel.s runtime/m68k/launcher_panel.bin

clean:
	rm -rf build
