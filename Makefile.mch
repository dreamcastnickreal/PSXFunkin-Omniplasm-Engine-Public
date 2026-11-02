# funkinmodchartpak asset pipeline: bake modchart.lua -> .mch
#
# Bakes all 4 available modchart songs into MCH7 (chunked container)
# with LZ4 compression and 4 keys.
#
# Usage:
#   make -f Makefile.mch          bake all 4 modcharts
#   make -f Makefile.mch clean    remove all .mch files

CHARTDIR ?= iso/chart
PYTHON ?= python
MODCHART_PAK = tools/funkinmodchartpak/funkinmodchartpak.py
MODCHART_EPS ?= 1
MODCHART_REDUCE_PERCENT ?= 100
MODCHART_KEYS ?= 4
MODCHART_ENGINE ?= all
MODCHART_FORMAT ?= mch7
MODCHART_COMPRESSION ?= lz4

MODCHART_SONGS := applecore cuberoot frustration ticking inspicable
MODCHART_OUTS := $(addprefix $(CHARTDIR)/,$(addsuffix .mch,$(MODCHART_SONGS)))

all: $(MODCHART_OUTS)

$(CHARTDIR)/applecore.mch:
	$(PYTHON) $(MODCHART_PAK) $(CHARTDIR)/applecore-modchart.lua --engine $(MODCHART_ENGINE) --keys $(MODCHART_KEYS) --chart $(CHARTDIR)/applecore.json --eps $(MODCHART_EPS) --no-dedupe --reduce-percent $(MODCHART_REDUCE_PERCENT) --out-format $(MODCHART_FORMAT) --compression $(MODCHART_COMPRESSION) --lz4-mode high_compression -o $@

$(CHARTDIR)/cuberoot.mch:
	$(PYTHON) $(MODCHART_PAK) $(CHARTDIR)/cuberoot-modchart.lua --engine $(MODCHART_ENGINE) --keys $(MODCHART_KEYS) --chart $(CHARTDIR)/cuberoot.json --eps $(MODCHART_EPS) --no-dedupe --reduce-percent $(MODCHART_REDUCE_PERCENT) --out-format $(MODCHART_FORMAT) --compression $(MODCHART_COMPRESSION) --lz4-mode high_compression -o $@

$(CHARTDIR)/frustration.mch:
	$(PYTHON) $(MODCHART_PAK) $(CHARTDIR)/frustration-modchart.lua --engine $(MODCHART_ENGINE) --keys $(MODCHART_KEYS) --chart $(CHARTDIR)/frustration.json --eps $(MODCHART_EPS) --no-dedupe --reduce-percent $(MODCHART_REDUCE_PERCENT) --out-format $(MODCHART_FORMAT) --compression $(MODCHART_COMPRESSION) --lz4-mode high_compression -o $@

$(CHARTDIR)/ticking.mch:
	$(PYTHON) $(MODCHART_PAK) $(CHARTDIR)/ticking-modchart.lua --engine $(MODCHART_ENGINE) --keys $(MODCHART_KEYS) --chart $(CHARTDIR)/ticking.json --eps $(MODCHART_EPS) --no-dedupe --reduce-percent $(MODCHART_REDUCE_PERCENT) --out-format $(MODCHART_FORMAT) --compression $(MODCHART_COMPRESSION) --lz4-mode high_compression -o $@

$(CHARTDIR)/inspicable.mch:
	$(PYTHON) $(MODCHART_PAK) $(CHARTDIR)/inspicable-modchart.lua --engine $(MODCHART_ENGINE) --keys $(MODCHART_KEYS) --chart $(CHARTDIR)/inspicable.json --eps $(MODCHART_EPS) --no-dedupe --reduce-percent $(MODCHART_REDUCE_PERCENT) --out-format $(MODCHART_FORMAT) --compression $(MODCHART_COMPRESSION) --lz4-mode high_compression -o $@

clean:
	rm -f $(MODCHART_OUTS)