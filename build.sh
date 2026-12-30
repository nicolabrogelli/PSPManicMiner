#!/bin/bash
# Compila il gioco in Linux o WSL; gli argomenti passano a make.
export PSPDEV="${PSPDEV:-$HOME/pspdev}" PATH="$PATH:${PSPDEV:-$HOME/pspdev}/bin"
cd "$(dirname "$0")" || exit 1
command -v psp-config > /dev/null || { echo "Manca il compilatore PSP (PSPDEV) in $PSPDEV"; exit 1; }
exec make -j"$(nproc)" "$@"
