#!/bin/sh
# Build and run the hl7132 differential harness (see README.md).
set -e
cd "$(dirname "$0")"
mkdir -p build
: "${HL_DRIVER:=../hl7132_charger.c}"
RENAMES="-Dhl7132_hw_init=stock_hw_init -Dhl7132_read_adc=stock_read_adc \
-Dhl7132_set_vbat_reg=stock_set_vbat_reg \
-Dhl7132_set_input_current=stock_set_input_current \
-Dhl7132_get_charging_enabled=stock_get_charging_enabled \
-Dhl7132_set_charging=stock_set_charging \
-Dhl7132_check_state=stock_check_state"
gcc -Wall -Wextra -Dstatic= -I inc $RENAMES -c -o build/stock_model.o stock_model.c
gcc -Wall -Wextra -Dstatic= -I inc -c -o build/hl7132_charger.o "$HL_DRIVER"
gcc -Wall -Wextra -I inc -c -o build/mock.o mock.c
gcc -Wall -Wextra -I inc -c -o build/harness.o harness.c
gcc -o build/hl7132-diff build/harness.o build/mock.o build/hl7132_charger.o build/stock_model.o
./build/hl7132-diff
