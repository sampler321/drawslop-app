#!/bin/bash
pip install -q --break-system-packages pillow; PART=tablet GITHUB_RUN_NUMBER=3001 native/android/emu_smoke.sh "$1" "$3"; echo "PART ended $?" | tee $3/part.txt; cp $3/../shots/log.txt $3/ 2>/dev/null; true
