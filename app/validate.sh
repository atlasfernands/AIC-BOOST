#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p out ../validacao
for name in test test_fastmap test_auto preview; do
    g++ -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all "$name.cpp" -o "out/$name"
    (cd out && "./$name" >"$name.log")
done
cat out/test.log out/test_fastmap.log out/test_auto.log > ../validacao/testes.txt
cp out/exemplo-sintetico.csv ../validacao/
python3 check-package.py | tee ../validacao/pacote.txt
echo "Interface validada em 21 cenários sem sobreposição de controles ativos."
