ROOT     := ../..
INC      := -I$(ROOT)/include -I$(ROOT)/src/text
CC       ?= gcc
CFLAGS   ?= -O2 -Wall -Wextra -std=c99
LDFLAGS  ?=

TEXT_SRC := \
	$(ROOT)/src/text/vtts_vi_g2p.c \
	$(ROOT)/src/text/vtts_vi_phoneme.c \
	$(ROOT)/src/text/vtts_vi_normalize.c \
	$(ROOT)/src/text/vtts_vi_lexicon.c \
	$(ROOT)/src/text/vtts_vi_number.c \
	$(ROOT)/src/text/vtts_vi_chunk.c \
	$(ROOT)/src/text/vtts_sentence_split.c \
	$(ROOT)/src/text/vtts_text_pipeline.c

CORE_SRC := \
	$(ROOT)/src/core/vtts_status.c \
	$(ROOT)/src/core/vtts_pipeline.c

AUDIO_SRC := \
	$(ROOT)/src/audio/vtts_audio_convert.c \
	$(ROOT)/src/audio/vtts_audio_postprocess.c \
	$(ROOT)/src/audio/vtts_audio_buffer.c

BE_SRC := \
	$(ROOT)/src/backend/vtts_backend_stub.c

all: test_pip

test_pip: test_pip.c $(TEXT_SRC) $(CORE_SRC) $(AUDIO_SRC) $(BE_SRC)
	$(CC) $(CFLAGS) $(INC) -o $@ test_pip.c $(TEXT_SRC) $(CORE_SRC) $(AUDIO_SRC) $(BE_SRC) $(LDFLAGS)

clean:
	rm -f test_pip test_onnx_wav test_bench

.PHONY: all clean
