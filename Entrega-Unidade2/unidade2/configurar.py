"""Gera constantes para o compilador C a partir da cache L1 de dados local."""
from math import isqrt
from pathlib import Path
import subprocess
import struct

try:
    l1 = int(subprocess.check_output(["getconf", "LEVEL1_DCACHE_SIZE"], text=True))
except (ValueError, OSError, subprocess.CalledProcessError):
    l1 = 0
if l1 <= 0:
    for item in Path("/sys/devices/system/cpu/cpu0/cache").glob("index*"):
        if (item/"level").read_text().strip() == "1" and (item/"type").read_text().strip() in ("Data", "Unified"):
            s = (item/"size").read_text().strip().upper()
            l1 = int(s.rstrip("KM")) * {"K":1024, "M":1024**2}.get(s[-1], 1)
            break
if l1 <= 0:
    raise SystemExit("Não foi possível detectar L1 de dados. Confira getconf e /sys.")
# Reservamos 25% de margem. Três blocos quadrados devem caber nos 75% restantes.
limite = isqrt((l1 * 3 // 4) // (3 * struct.calcsize("f")))
bloco = max(1, limite // 8 * 8) if limite >= 8 else max(1, limite)
Path("cache.h").write_text(f"#define L1_BYTES {l1}\n#define BLOCO {bloco}\n")
print(f"Cache L1 de dados = {l1} bytes. Bloco = {bloco} x {bloco}.")
