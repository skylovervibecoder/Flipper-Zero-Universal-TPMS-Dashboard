# Test host-side (PC, nessun Flipper necessario):  make -C tests
CC ?= gcc
CFLAGS = -std=gnu11 -Wall -Wextra -O1 -g
STUBS = -Istubs
APP = ..

all: syntax test_native_codec test_safe_file
	./test_native_codec
	./test_safe_file

# Controllo sintattico dell'app e dei moduli contro stub delle API Flipper
syntax:
	for f in universal_tpms_dashboard.c utd_proto.c radio_device.c safe_file.c lf_wake.c native_codec.c; do \
	  $(CC) -std=gnu11 -fsyntax-only -Wall -Wextra $(STUBS) -I$(APP) $(APP)/$$f || exit 1; done
	@echo "syntax: OK"

test_native_codec: test_native_codec.c $(APP)/native_codec.c $(APP)/native_codec.h ref_original.h
	$(CC) -std=c11 -Wall -Wextra -O1 -g -o $@ test_native_codec.c $(APP)/native_codec.c

test_safe_file: test_safe_file.c fs_stub.c $(APP)/safe_file.c $(APP)/safe_file.h
	$(CC) $(CFLAGS) $(STUBS) -I$(APP) -o $@ test_safe_file.c fs_stub.c $(APP)/safe_file.c

clean:
	rm -f test_native_codec test_safe_file
