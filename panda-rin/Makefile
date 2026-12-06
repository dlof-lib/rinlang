# Panda rin 0.1 — Makefile
# المتطلبات: g++ >= 13 (C++23)، zlib (libz-dev)، make. لا شيء آخر.
#
#   make            ← يبني build/panda (النواة C++ + محرّك rin)
#   make deb        ← يبني panda-rin_0.1_<arch>.deb باستخدام panda نفسه
#   make test       ← اختبار شامل: ينشئ تطبيقاً ويحزّمه ويفحص الـ deb
#   make clean

VERSION  := $(shell cat VERSION)
ARCH     := $(shell dpkg --print-architecture 2>/dev/null || echo amd64)
CXX      ?= g++
CXXSTD   := -std=c++23
# zlib ساكنة إن وُجدت (تقلّل اعتماديات الحزمة إلى libc6 فقط)
ZLIB     := $(shell test -f /usr/lib/$(shell gcc -dumpmachine)/libz.a && echo -l:libz.a || echo -lz)
ENG      := ../app/src/main/cpp
BUILD    := build
OBJ      := $(BUILD)/obj

# نفس قائمة الملفات التي يبني بها مشروع rin مفسّره (cli/linux) — انظر rin-linux-x64/build_from_source.sh
CORE := rin_lexer rin_parser rin_make rin_accel rin_rcjit rin_container_sql rin_artifact rin_interpreter \
        toolchain/rin_toolchain binfmt/elf_format binfmt/ar_format binfmt/pe_format binfmt/macho_format \
        binfmt/coff_obj loader_ui/library_loader_ui rin_http rin_c_api indsin/rin_indsin_c_api \
        diagnostics/diagnostic diagnostics/source_manager diagnostics/diagnostic_engine diagnostics/diagnostic_renderer \
        clc/clc_container clc/clc_compress clc/clc_security clc/clc_rin_opt clc/clc_zip_import clc/sha256

ENG_OBJS := $(addprefix $(OBJ)/engine_,$(addsuffix .o,$(subst /,_,$(CORE))))
PANDA_SRCS := panda_main panda_host panda_deb panda_payload panda_util
PANDA_OBJS := $(addprefix $(OBJ)/,$(addsuffix .o,$(PANDA_SRCS)))

CXXFLAGS_ENGINE := $(CXXSTD) -O2 -w -I$(ENG)
CXXFLAGS_PANDA  := $(CXXSTD) -O2 -Wall -Wextra -Wno-unused-parameter -I$(ENG) -Isrc/cpp -DPANDA_VERSION='"$(VERSION)"'

.PHONY: all deb test clean engine
all: $(BUILD)/panda $(BUILD)/rinc

# rinc: مترجم rin → C (وضع native). مصدره من مشروع rin.
$(BUILD)/rinc: ../compiler/rinc.cpp
	@mkdir -p $(BUILD)
	$(CXX) $(CXXSTD) -O2 -w -I$(ENG) $< -o $@
	strip $@

engine: $(ENG_OBJS)

# قاعدة لكل ملف محرّك (أسماء الملفات تحوي _ لذا لا نستعمل قاعدة نمطية)
define ENG_RULE
$(OBJ)/engine_$(subst /,_,$(1)).o: $(ENG)/$(1).cpp
	@mkdir -p $(OBJ)
	$(CXX) $(CXXFLAGS_ENGINE) -c $$< -o $$@
endef
$(foreach f,$(CORE),$(eval $(call ENG_RULE,$(f))))

$(OBJ)/%.o: src/cpp/%.cpp $(wildcard src/cpp/*.h)
	@mkdir -p $(OBJ)
	$(CXX) $(CXXFLAGS_PANDA) -c $< -o $@

$(BUILD)/panda: $(ENG_OBJS) $(PANDA_OBJS)
	$(CXX) $^ -o $@ -static-libstdc++ -static-libgcc $(ZLIB) -lpthread -ldl
	strip -o $@.stripped $@ && mv $@.stripped $@
	@echo "built: $@"

deb: $(BUILD)/panda
	bash scripts/make-self-deb.sh

test: $(BUILD)/panda
	bash tests/run.sh

clean:
	rm -rf $(BUILD)
