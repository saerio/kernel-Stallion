#!/bin/bash
# run.sh: build and run the stallion panel differential harness
set -u
cd "$(dirname "$0")"

python3 gen_stock.py || exit 1

# stock dcs helper header, verbatim, with system includes redirected to inc/
cp src/common/include/gs_panel/dcs_helper.h dcs_helper_stock.h

mkdir -p inc/linux inc/drm/display inc/drm inc/video
[ -f inc/linux/version.h ] || cat > inc/linux/version.h <<'EOF'
#ifndef _LINUX_VERSION_H
#define _LINUX_VERSION_H
#define LINUX_VERSION_CODE 393728
#define KERNEL_VERSION(a,b,c) (((a) << 16) + ((b) << 8) + (c))
#endif
EOF
for h in drm/display/drm_dsc.h drm/drm_mipi_dsi.h drm/drm_dsc.h \
	 linux/backlight.h linux/delay.h linux/gpio/consumer.h linux/hex.h \
	 linux/unaligned.h linux/init.h linux/mod_devicetable.h linux/module.h \
	 linux/mutex.h linux/workqueue.h video/mipi_display.h \
	 drm/drm_connector.h drm/drm_modes.h drm/drm_panel.h; do
	mkdir -p "inc/$(dirname "$h")"
	[ -f "inc/$h" ] || echo "#pragma once" > "inc/$h"
done

CFLAGS="-std=gnu11 -g -Wall -Wno-unused -Wno-unused-variable -Wno-unused-parameter -I. -Iinc"
gcc $CFLAGS -c port_side.c -o out_port.o 2> err_port.txt || { echo "PORT COMPILE FAIL"; head -40 err_port.txt; exit 1; }
gcc $CFLAGS -c stock_model.c -o out_stock.o 2> err_stock.txt || { echo "STOCK COMPILE FAIL"; head -60 err_stock.txt; exit 1; }
gcc $CFLAGS -c harness.c -o out_harness.o 2> err_harness.txt || { echo "HARNESS COMPILE FAIL"; head -40 err_harness.txt; exit 1; }
gcc out_port.o out_stock.o out_harness.o -o harness 2> err_link.txt || { echo "LINK FAIL"; head -40 err_link.txt; exit 1; }

run_diff() {
	local tag="$1"; shift
	./harness "$tag" "$@" || return 1
	if diff -u "out/$tag.stock.trace" "out/$tag.port.trace" > "out/$tag.diff"; then
		echo "$tag: IDENTICAL ($(wc -l < out/$tag.stock.trace) events)"
	else
		echo "$tag: DIFF ($(grep -c '^[+-]' out/$tag.diff) diff lines)"
	fi
}

run_diff s1-normal
run_diff s2-fail-init 60
run_diff s3-refuse-reads 0 1
./harness s4-prepare-fail-vci vci || echo "s4-vci FAILED"
./harness s4-prepare-fail-vddd vddd || echo "s4-vddd FAILED"
./harness s4-prepare-fail-vddi vddi || echo "s4-vddi FAILED"
