#!/bin/sh
# Build and run the FT3683U differential harness.
set -e
cd "$(dirname "$0")"
: "${FT_DRIVER:=../focaltech_ft3683u.c}"
CFLAGS="-O1 -Wall -Wno-unused -Wno-address -Iinc -D_FORTIFY_SOURCE=0"
gcc $CFLAGS -include kapi.h -Dstatic= -c "$FT_DRIVER" -o drv.o
gcc $CFLAGS -include kapi.h -Dstatic= -c stock_model.c -o stock_model.o
gcc $CFLAGS -o harness harness.c stock_model.o drv.o
./harness
