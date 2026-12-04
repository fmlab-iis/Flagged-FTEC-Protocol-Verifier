# The WebAssembly builds behind the website's two playgrounds. Run from the
# repository root as `make site` (it fetches SPBDD first); needs Emscripten
# (emcc/em++/emar on PATH).
#
#   site/playground/ftec.{js,wasm}   the verifier, ftec_main() instead of main()
#   site/playground/protocols.json   every protocol in protocols/, for the picker
#   site/results/results.json        web/results.json (tools/site_bench.py), for the results page

EMCXX ?= em++
EMCC  ?= emcc
EMAR  ?= emar

SPBDD_SRC ?= third_party/spbdd-src
WASM_LIB  := $(SPBDD_SRC)/build-wasm/libspbdd.a
# CaDiCaL's library sources, compiled with Emscripten into an archive of their own.
CADICAL_SRC ?= third_party/cadical-src
CADICAL_WASM_DIR := third_party/cadical-wasm
CADICAL_WASM_LIB := $(CADICAL_WASM_DIR)/libcadical.a
OPT       := -O3 -DNDEBUG -fexceptions

COMMON_LD := -fexceptions -sMODULARIZE=1 -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=4GB \
             -sENVIRONMENT=web,worker,node

FTEC_SRC := src/ftec_verify_main.cpp src/fpdl/parser.cpp src/ftec/qasm.cpp src/ftec/dag.cpp \
            src/ftec/verify.cpp src/ftec/spbdd_backend.cpp src/ftec/circuit_check.cpp \
            src/ftec/rounds.cpp src/ftec/sat_backend.cpp src/ftec/qasm_export.cpp

.PHONY: all spbdd-playground FORCE
all: site/playground/ftec.js site/playground/protocols.json site/results/results.json

spbdd-playground: web/spbdd-playground/spbdd.js

# SPBDD's own Makefile again, with Emscripten and a build directory of its own
# so the native build is left alone.
$(WASM_LIB): $(SPBDD_SRC)/include/spbdd/bdd.h
	$(MAKE) -C $(SPBDD_SRC) build-wasm/libspbdd.a BUILD=build-wasm \
	    CC=$(EMCC) CXX=$(EMCXX) AR=$(EMAR) CXXFLAGS='-std=c++17 $(OPT)'

$(CADICAL_WASM_LIB): $(CADICAL_SRC)/src/cadical.hpp
	rm -rf $(CADICAL_WASM_DIR) && mkdir -p $(CADICAL_WASM_DIR)/obj
	for f in $$(ls $(CADICAL_SRC)/src/*.cpp | grep -v -e '/cadical.cpp$$' -e '/mobical.cpp$$'); do \
	    $(EMCXX) -std=c++17 $(OPT) -DNDEBUG -DNBUILD -DNTRACING -DNCONTRACTS -c $$f \
	        -o $(CADICAL_WASM_DIR)/obj/$$(basename $$f .cpp).o || exit 1; \
	done
	for f in $(CADICAL_SRC)/src/*.c; do \
	    $(EMCC) $(OPT) -DNDEBUG -c $$f -o $(CADICAL_WASM_DIR)/obj/$$(basename $$f .c).o || exit 1; \
	done
	$(EMAR) rcs $@ $(CADICAL_WASM_DIR)/obj/*.o

site/playground/ftec.js: $(FTEC_SRC) $(wildcard include/*/*.hpp) web/wasm_main.h $(WASM_LIB) $(CADICAL_WASM_LIB)
	@mkdir -p $(@D)
	$(EMCXX) -std=c++20 $(OPT) -include web/wasm_main.h -Dmain=ftec_main \
	    -Iinclude -I$(SPBDD_SRC)/include -I$(CADICAL_SRC)/src $(FTEC_SRC) $(WASM_LIB) $(CADICAL_WASM_LIB) $(COMMON_LD) \
	    -sEXPORT_NAME=createFtec -sEXPORTED_FUNCTIONS=_ftec_main,_malloc,_free \
	    -sEXPORTED_RUNTIME_METHODS='["FS","stringToUTF8","lengthBytesUTF8"]' -o $@

# The SPBDD playground is parked in web/spbdd-playground/ and not published;
# `make spbdd-playground` still builds it.
web/spbdd-playground/spbdd.js: web/spbdd_bind.cpp $(WASM_LIB)
	@mkdir -p $(@D)
	$(EMCXX) -std=c++17 $(OPT) -I$(SPBDD_SRC)/include $< $(WASM_LIB) --bind $(COMMON_LD) \
	    -sEXPORT_NAME=createSpbdd -o $@

# Rebuilt every time: it is cheap, and protocol directory names contain
# brackets, which make would read as patterns in a prerequisite list.
site/playground/protocols.json: FORCE
	python3 web/bundle_protocols.py protocols tests/expected.txt $@ web/results.json

site/results/results.json: FORCE
	python3 web/results_json.py web/results.json protocols $@
