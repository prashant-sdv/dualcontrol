# DualControl - build for QNX SDP 8.0
#
#   source ~/qnx800/qnxsdp-env.sh      # puts qcc on PATH
#   make                               # x86_64 (QEMU VM)
#   make ARCH=aarch64le                # Raspberry Pi 4 / ARM targets
#
# Output: build/<arch>/dc_*

ARCH    ?= x86_64
CC      := qcc -Vgcc_nto$(ARCH)
CFLAGS  := -O2 -g -Wall -Wextra -Icommon
OUT     := build/$(ARCH)

COMMON  := common/dc_rules.c common/dc_core.c common/dc_vehicle_model.c \
           common/dc_line.c common/dc_util.c common/dc_qnx.c
HEADERS := $(wildcard common/*.h)
PROGS   := dc_vehicle dc_gate dc_bridge dc_say dc_sms dc_vctl dc_rogue dc_hog
SCRIPTS := scripts/dc_start.sh scripts/dc_demo.sh

.PHONY: all clean

all: $(addprefix $(OUT)/,$(PROGS))
	@cp $(SCRIPTS) $(OUT)/
	@chmod +x $(OUT)/*.sh
	@echo "Built for $(ARCH): $(OUT)/"

# The bridge uses TCP sockets: link the QNX socket library.
$(OUT)/dc_bridge: src/dc_bridge.c $(COMMON) $(HEADERS) | $(OUT)
	$(CC) $(CFLAGS) -o $@ src/dc_bridge.c $(COMMON) -lsocket

$(OUT)/dc_%: src/dc_%.c $(COMMON) $(HEADERS) | $(OUT)
	$(CC) $(CFLAGS) -o $@ $< $(COMMON)

$(OUT):
	mkdir -p $@

clean:
	rm -rf build
