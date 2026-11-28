#!/bin/bash
# Double-click this file to build and install OutCold 808 Clear.
bash "$(dirname "$0")/build.sh"
echo ""
read -n 1 -s -r -p "Press any key to close this window."
