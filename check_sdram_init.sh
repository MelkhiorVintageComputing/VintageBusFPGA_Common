#!/bin/bash

GOODPHY=`grep csr_base,ddrphy csr.csv | awk -F, '{ print $3 }'`
GOODSDRAM=`grep csr_base,sdram csr.csv | awk -F, '{ print $3 }'`

# the 'name = 0x...' assignment (or keyword argument), not the other uses of the name
USEPHY=`grep -h -E '^[[:space:]]*ddrphy_base[[:space:]]*=[[:space:]]*0x' *soc.py | head -1 | sed -e 's/.*=[[:space:]]*//' -e 's/[ ,#].*//'`
USESDRAM=`grep -h -E '^[[:space:]]*sdram_dfii_base[[:space:]]*=[[:space:]]*0x' *soc.py | head -1 | sed -e 's/.*=[[:space:]]*//' -e 's/[ ,#].*//'`

RET=0

if test $GOODPHY != $USEPHY; then
    echo "WARNING WARNING WARNING PHY has wrong CSR base in SDRAM initilizer WARNING WARNING WARNING"
    RET=-1
fi
if test $GOODSDRAM != $USESDRAM; then
    echo "WARNING WARNING WARNING PHY has wrong CSR base in SDRAM initilizer WARNING WARNING WARNING"
    RET=-1
fi

exit $RET

