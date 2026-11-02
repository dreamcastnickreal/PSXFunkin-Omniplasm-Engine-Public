# funkinmodchartpak is a zero-dependency Python tool (no .exe to build).
# `make` just byte-compiles it as a sanity check; use it directly:
#   python tools/funkinmodchartpak/funkinmodchartpak.py modchart.lua --keys 4 -o song.mch
all:
	python -m py_compile funkinmodchartpak.py

clean:
	rm -rf __pycache__ *.pyc
