#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p .build
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_core.cpp -o .build/test_core
.build/test_core
"${CXX:-g++}" -std=c++17 -O2 replay.cpp -o .build/replay
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_ntp.cpp -o .build/test_ntp
.build/test_ntp
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wno-unused-function -DOAR_HOST_TEST -I mock test_storage.cpp -o .build/test_storage
.build/test_storage
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_measurement.cpp -o .build/test_measurement
.build/test_measurement
python3 test_mqtt_payload.py
python3 test_mqtt_client.py
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_retained.cpp -o .build/test_retained
.build/test_retained
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_cache.cpp -o .build/test_cache
.build/test_cache
python3 test_web_build.py
python3 test_server_lifecycle.py
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_ota.cpp -o .build/test_ota
.build/test_ota ../firmware/OpenAlphaReader.bin
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_stability.cpp -o .build/test_stability
.build/test_stability

python3 test_dma_recovery.py
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_http.cpp -o .build/test_http
.build/test_http
for script in *.cjs; do node "$script"; done
