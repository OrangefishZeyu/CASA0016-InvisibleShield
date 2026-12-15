"""Fetch the pinned upstream dataset without changing it or the model."""
from hashlib import sha256
from pathlib import Path
from urllib.request import urlopen

url = "https://raw.githubusercontent.com/MohamedZabad/ai-vape-monitor/7454aca226ae2501306b751c5f51735a7395414f/data/real_sensor_data.csv"
path = Path(__file__).with_name("vapesense_pms.csv")
digest = "c4f451f7527468ef57e4b1b3e6d012184f46e2f16c8cc7411168b643a544932c"
data = path.read_bytes() if path.exists() else urlopen(url, timeout=40).read()
if sha256(data).hexdigest() != digest:
    raise ValueError("Unexpected input. Check the upstream revision and line endings.")
if not path.exists():
    path.write_bytes(data)
print("Verified", path.name, digest)
