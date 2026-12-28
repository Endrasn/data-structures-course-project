CC ?= cc
CFLAGS ?= -O2 -g
WARNINGS = -std=c11 -Wall -Wextra -Wpedantic -Werror
SAN_FLAGS = -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all

.PHONY: test sanitize test-large

test sanitize test-large:
	@set -eu; \
	mkdir -p Temp; \
	work=$$(mktemp -d "$$PWD/Temp/unit.XXXXXXXX"); \
	trap 'rm -rf "$$work"' EXIT; \
	export TMPDIR="$$work"; \
	for module in min_heap freq huffman bitstream; do \
	    set -- "src/$$module.c"; \
	    if [ "$$module" = huffman ]; then set -- "$$@" src/min_heap.c src/freq.c; fi; \
	    $(CC) $(CPPFLAGS) -Iinclude $(CFLAGS) $(WARNINGS) $(if $(filter sanitize,$@),$(SAN_FLAGS)) \
	        "tests/test_$$module.c" "$$@" $(LDFLAGS) -o "$$work/test_$$module"; \
	    (cd "$$work" && "./test_$$module" $(if $(filter test-large,$@),--large)); \
	done
