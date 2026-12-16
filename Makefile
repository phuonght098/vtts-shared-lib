CC          ?= gcc
PKG_CONFIG  ?= pkg-config
PREFIX      ?= /usr
LIBDIR      ?= $(PREFIX)/lib
INCLUDEDIR  ?= $(PREFIX)/include
BINDIR      ?= $(PREFIX)/bin

VERSION     := 1.0.0
SOVERSION   := 1

DEV_ESPEAK  ?= 1
ORT_VER     ?= 1.23.2
USE_ALSA    ?= $(shell $(PKG_CONFIG) --exists alsa 2>/dev/null && echo 1 || echo 0)
USE_RPATH   ?= 1
SYS_VTTS    ?= 0

HOST_ARCH   := $(shell uname -m)
TARGET_ARCH ?= $(HOST_ARCH)

ifeq ($(TARGET_ARCH),x86_64)
  ORT_ARCH  := linux-x64
else ifeq ($(TARGET_ARCH),aarch64)
  ORT_ARCH  := linux-aarch64
else ifeq ($(TARGET_ARCH),arm64)
  ORT_ARCH  := linux-aarch64
else
  ORT_ARCH  := $(TARGET_ARCH)
endif

BUILD_DIR   := build/$(TARGET_ARCH)
OBJ_DIR     := $(BUILD_DIR)/obj
TP_DIR      := third_party/onnxruntime
DEFAULT_ORT := $(TP_DIR)/$(ORT_ARCH)

ORT_DIR     ?= $(DEFAULT_ORT)
ORT_TGZ     := onnxruntime-$(ORT_ARCH)-$(ORT_VER).tgz
ORT_URL     := https://github.com/microsoft/onnxruntime/releases/download/v$(ORT_VER)/$(ORT_TGZ)

ORT_INC_SUB := $(shell \
  if [ -f "$(ORT_DIR)/include/onnxruntime/core/session/onnxruntime_c_api.h" ]; then echo "include/onnxruntime/core/session"; \
  elif [ -f "$(ORT_DIR)/include/onnxruntime/onnxruntime_c_api.h" ]; then echo "include/onnxruntime"; \
  else echo "include"; fi)

CFLAGS_BASE := -O2 -g -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L $(CFLAGS)
CFLAGS_LIB  := $(CFLAGS_BASE) -fPIC -fvisibility=hidden
INC_FLAGS   := -Iinclude -Isrc/text -I"$(ORT_DIR)/$(ORT_INC_SUB)"

ifeq ($(SAN),asan)
  SAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -O1
else ifeq ($(SAN),tsan)
  SAN_FLAGS := -fsanitize=thread -fno-omit-frame-pointer -O1
else
  SAN_FLAGS :=
endif

ifeq ($(USE_ALSA),1)
  ALSA_CFLAGS := -DVTTS_USE_ALSA=1 $(shell $(PKG_CONFIG) --cflags alsa 2>/dev/null)
  ALSA_LIBS   := $(shell $(PKG_CONFIG) --libs alsa 2>/dev/null || echo "-lasound")
else
  ALSA_CFLAGS :=
  ALSA_LIBS   :=
endif

CORE_SRC := \
  src/core/vtts_status.c \
  src/core/vtts_pipeline.c \
  src/core/vtts_pkg.c \
  src/core/vtts_engine.c \
  src/core/vtts_session.c \
  src/platform/posix/vtts_mmap.c

AUDIO_SRC := \
  src/audio/vtts_audio_convert.c \
  src/audio/vtts_audio_postprocess.c \
  src/audio/vtts_audio_buffer.c

BE_SRC := \
  src/backend/vtts_backend_onnx.c

VI_TEXT_SRC := \
  src/text/vtts_vi_g2p.c \
  src/text/vtts_vi_phoneme.c \
  src/text/vtts_vi_normalize.c \
  src/text/vtts_vi_lexicon.c \
  src/text/vtts_vi_number.c \
  src/text/vtts_vi_chunk.c

ifeq ($(DEV_ESPEAK),1)
  TEXT_SRC   := src/text/vtts_sentence_split.c src/text/vtts_text_espeak_dev.c
  CFLAGS_LIB += -DVTTS_DEV_ESPEAK=1
  EXTRA_LIBS := -lespeak-ng
else
  TEXT_SRC   := src/text/vtts_sentence_split.c src/text/vtts_text_pipeline.c $(VI_TEXT_SRC)
  EXTRA_LIBS :=
endif

LIB_SRCS := $(CORE_SRC) $(AUDIO_SRC) $(BE_SRC) $(TEXT_SRC)
LIB_OBJS := $(patsubst %.c,$(OBJ_DIR)/%.o,$(LIB_SRCS))

LIB_SO_VER := $(BUILD_DIR)/libvtts.so.$(SOVERSION)
LIB_SO     := $(BUILD_DIR)/libvtts.so
PC_FILE    := $(BUILD_DIR)/vtts.pc

CLI_BIN    := $(BUILD_DIR)/vtts-cli
HTTPD_BIN  := $(BUILD_DIR)/vtts-httpd
TEST_API   := $(BUILD_DIR)/test_vtts_api
TEST_BENCH := $(BUILD_DIR)/test_bench
TEST_PIP   := $(BUILD_DIR)/test_pip
TEST_PI4   := $(BUILD_DIR)/test_pi4_verify

MODEL_DEFAULT ?= vi_VN-vais1000-medium.vtts

RESOLVE_ORT_LIB = ORT_LIB="$$( [ -d "$(ORT_DIR)/lib64" ] && cd "$(ORT_DIR)/lib64" && pwd || (cd "$(ORT_DIR)/lib" && pwd) )"

ifeq ($(SYS_VTTS),1)
  APP_DEP    :=
  APP_LFLAGS := -lvtts
else
  APP_DEP    := $(LIB_SO)
  APP_LFLAGS := -L"$(BUILD_DIR)" -lvtts
endif

.PHONY: all lib apps ort clean distclean test pi4-verify check-no-espeak install install-lib install-apps

all: lib apps $(TEST_API) $(TEST_BENCH) $(TEST_PIP) $(TEST_PI4)
lib: $(LIB_SO) $(PC_FILE)
apps: $(CLI_BIN) $(HTTPD_BIN)

ort:
	@if [ ! -f "$(ORT_DIR)/$(ORT_INC_SUB)/onnxruntime_c_api.h" ]; then \
	  if [ "$(ORT_DIR)" = "$(DEFAULT_ORT)" ]; then \
	    if [ -d "onnxruntime-$(ORT_ARCH)-$(ORT_VER)" ]; then \
	      echo "[ORT] Chuyển onnxruntime-$(ORT_ARCH)-$(ORT_VER) -> $(DEFAULT_ORT)..."; \
	      mkdir -p "$(TP_DIR)"; \
	      mv "onnxruntime-$(ORT_ARCH)-$(ORT_VER)" "$(DEFAULT_ORT)"; \
	    else \
	      echo "[ORT] Đang tải $(ORT_TGZ)..."; \
	      mkdir -p "$(TP_DIR)"; \
	      if command -v curl >/dev/null 2>&1; then \
	        curl -fL --retry 3 -o "$(TP_DIR)/$(ORT_TGZ)" "$(ORT_URL)"; \
	      elif command -v wget >/dev/null 2>&1; then \
	        wget -O "$(TP_DIR)/$(ORT_TGZ)" "$(ORT_URL)"; \
	      else \
	        echo "Lỗi: Cần curl hoặc wget"; exit 1; \
	      fi; \
	      tar -xzf "$(TP_DIR)/$(ORT_TGZ)" -C "$(TP_DIR)"; \
	      mv "$(TP_DIR)/onnxruntime-$(ORT_ARCH)-$(ORT_VER)" "$(DEFAULT_ORT)"; \
	      rm -f "$(TP_DIR)/$(ORT_TGZ)"; \
	    fi; \
	  else \
	    echo "Lỗi: Không tìm thấy onnxruntime_c_api.h tại $(ORT_DIR)/$(ORT_INC_SUB)"; exit 1; \
	  fi; \
	fi

$(OBJ_DIR)/%.o: %.c | ort
	@mkdir -p "$(dir $@)"
	$(CC) $(CFLAGS_LIB) $(SAN_FLAGS) $(INC_FLAGS) -c "$<" -o "$@"

$(LIB_SO_VER): $(LIB_OBJS)
	@mkdir -p "$(BUILD_DIR)"
	@if [ "$(USE_RPATH)" = "1" ]; then \
	  $(RESOLVE_ORT_LIB); \
	  RPATH_FLAGS="-Wl,-rpath,'$$ORIGIN' -Wl,-rpath,\"$$ORT_LIB\""; \
	  LORT="-L\"$$ORT_LIB\""; \
	else \
	  RPATH_FLAGS=""; \
	  LORT="-L\"$(ORT_DIR)/lib\" -L\"$(ORT_DIR)/lib64\""; \
	fi; \
	eval $(CC) -shared $(SAN_FLAGS) $(LDFLAGS) -Wl,-soname,libvtts.so.$(SOVERSION) \
	  $(LIB_OBJS) $$LORT $$RPATH_FLAGS \
	  -lonnxruntime $(EXTRA_LIBS) -lpthread -lm -o "$@"

$(LIB_SO): $(LIB_SO_VER)
	ln -sf "libvtts.so.$(SOVERSION)" "$@"

$(PC_FILE):
	@mkdir -p "$(BUILD_DIR)"
	@{ \
	  echo "prefix=$(PREFIX)"; \
	  echo "exec_prefix=\$${prefix}"; \
	  echo "libdir=$(LIBDIR)"; \
	  echo "includedir=$(INCLUDEDIR)"; \
	  echo ""; \
	  echo "Name: vtts"; \
	  echo "Description: Shared Vietnamese TTS library (v1)"; \
	  echo "Version: $(VERSION)"; \
	  echo "Cflags: -I\$${includedir}"; \
	  echo "Libs: -L\$${libdir} -lvtts"; \
	} > "$@"

$(CLI_BIN): apps/vtts_cli.c $(APP_DEP)
	@mkdir -p "$(BUILD_DIR)"
	@if [ "$(USE_RPATH)" = "1" ] && [ "$(SYS_VTTS)" != "1" ]; then \
	  $(RESOLVE_ORT_LIB); \
	  RPATH_FLAGS="-Wl,-rpath,'$$ORIGIN' -Wl,-rpath,\"$$ORT_LIB\" -Wl,-rpath-link,\"$$ORT_LIB\""; \
	else \
	  RPATH_FLAGS=""; \
	fi; \
	eval $(CC) $(CFLAGS_BASE) $(SAN_FLAGS) $(ALSA_CFLAGS) -Iinclude "$<" \
	  $(LDFLAGS) $(APP_LFLAGS) $$RPATH_FLAGS $(ALSA_LIBS) -lpthread -o "$@"

$(HTTPD_BIN): apps/vtts_httpd.c $(APP_DEP)
	@mkdir -p "$(BUILD_DIR)"
	@if [ "$(USE_RPATH)" = "1" ] && [ "$(SYS_VTTS)" != "1" ]; then \
	  $(RESOLVE_ORT_LIB); \
	  RPATH_FLAGS="-Wl,-rpath,'$$ORIGIN' -Wl,-rpath,\"$$ORT_LIB\" -Wl,-rpath-link,\"$$ORT_LIB\""; \
	else \
	  RPATH_FLAGS=""; \
	fi; \
	eval $(CC) $(CFLAGS_BASE) $(SAN_FLAGS) -Iinclude "$<" \
	  $(LDFLAGS) $(APP_LFLAGS) $$RPATH_FLAGS -lpthread -o "$@"

$(TEST_API): tests/pipeline/test_vtts_api.c $(LIB_SO)
	$(RESOLVE_ORT_LIB); \
	$(CC) $(CFLAGS_BASE) $(SAN_FLAGS) -Iinclude "$<" \
	  $(LDFLAGS) -L"$(BUILD_DIR)" -Wl,-rpath,'$$ORIGIN' -Wl,-rpath,"$$ORT_LIB" -Wl,-rpath-link,"$$ORT_LIB" \
	  -lvtts -lpthread -o "$@"

$(TEST_PI4): tests/pipeline/test_pi4_verify.c $(LIB_SO)
	$(RESOLVE_ORT_LIB); \
	$(CC) $(CFLAGS_BASE) $(SAN_FLAGS) -Iinclude "$<" \
	  $(LDFLAGS) -L"$(BUILD_DIR)" -Wl,-rpath,'$$ORIGIN' -Wl,-rpath,"$$ORT_LIB" -Wl,-rpath-link,"$$ORT_LIB" \
	  -lvtts -lpthread -o "$@"

$(TEST_BENCH): tests/pipeline/test_bench.c $(LIB_OBJS)
	$(RESOLVE_ORT_LIB); \
	$(CC) $(CFLAGS_BASE) $(SAN_FLAGS) $(INC_FLAGS) \
	  -DVTTS_DEV_ESPEAK=$(DEV_ESPEAK) \
	  "$<" $(LIB_OBJS) \
	  $(LDFLAGS) -L"$$ORT_LIB" -Wl,-rpath,"$$ORT_LIB" \
	  -lonnxruntime $(EXTRA_LIBS) -lpthread -lm \
	  -o "$@"

$(TEST_PIP): tests/pipeline/test_pip.c \
  src/core/vtts_status.c src/core/vtts_pipeline.c \
  $(AUDIO_SRC) $(VI_TEXT_SRC) \
  src/text/vtts_sentence_split.c src/text/vtts_text_pipeline.c \
  src/backend/vtts_backend_stub.c
	@mkdir -p "$(BUILD_DIR)"
	$(CC) $(CFLAGS_BASE) $(SAN_FLAGS) -Iinclude -Isrc/text $^ $(LDFLAGS) -lm -o "$@"

test: all
	@echo "=== [1/3] Pipeline unit test (stub) ==="
	./"$(TEST_PIP)"
	@if [ ! -f "$(MODEL_DEFAULT)" ]; then \
	  echo "Bỏ qua test ORT vì thiếu $(MODEL_DEFAULT)"; \
	else \
	  echo "=== [2/3] Public API v1 test ==="; \
	  ./"$(TEST_API)" "$(MODEL_DEFAULT)"; \
	  echo "=== [3/3] Benchmark 20 loops (16kHz) ==="; \
	  ./"$(TEST_BENCH)" vi_VN-vais1000-medium.onnx 20 4 16000; \
	fi

pi4-verify: $(TEST_PI4)
	./"$(TEST_PI4)" "$(MODEL_DEFAULT)" 1000 4

check-no-espeak: $(LIB_SO_VER)
	@if ldd "$(LIB_SO_VER)" | grep -qi espeak; then \
	  echo "FAIL: Bản phát hành vẫn đang link libespeak-ng!"; exit 1; \
	else \
	  echo "PASS: Không phụ thuộc libespeak-ng."; \
	fi

install-lib: $(LIB_SO) $(PC_FILE)
	install -d "$(DESTDIR)$(LIBDIR)/pkgconfig" "$(DESTDIR)$(INCLUDEDIR)"
	install -m 0755 "$(LIB_SO_VER)" "$(DESTDIR)$(LIBDIR)/libvtts.so.$(SOVERSION)"
	ln -sf "libvtts.so.$(SOVERSION)" "$(DESTDIR)$(LIBDIR)/libvtts.so"
	install -m 0644 include/vtts.h "$(DESTDIR)$(INCLUDEDIR)/vtts.h"
	install -m 0644 include/vtts_status.h "$(DESTDIR)$(INCLUDEDIR)/vtts_status.h"
	install -m 0644 "$(PC_FILE)" "$(DESTDIR)$(LIBDIR)/pkgconfig/vtts.pc"

install-apps: $(CLI_BIN) $(HTTPD_BIN)
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 0755 "$(CLI_BIN)" "$(DESTDIR)$(BINDIR)/vtts-cli"
	install -m 0755 "$(HTTPD_BIN)" "$(DESTDIR)$(BINDIR)/vtts-httpd"

install: install-lib install-apps

clean:
	rm -rf "$(BUILD_DIR)"

distclean:
	rm -rf build third_party
