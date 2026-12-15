"""Simulator using a freestanding WebAssembly target and Node.js."""
from pathlib import Path
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
compiler = sys.argv[1:] or ["clang++"]
checks = {"battery_power": "batteryPowerTest", "state_history": "stateHistoryTest",
          "deferred_log": "deferredLogTest", "cigarette_sketch": "sketchTest"}
runner = """
const binary = require('fs').readFileSync(process.argv[1]);
const entry = process.argv[2];
const api = new WebAssembly.Instance(new WebAssembly.Module(binary)).exports;
const line = api[entry]();
if (line) throw Error(entry + " failed on line " + line);
console.log(entry + " passed");
"""
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    for stub in ("Adafruit_NeoPixel.h", "DHT.h"):
        (work / stub).touch()
    for test, entry in checks.items():
        output = work / (test + ".wasm")
        subprocess.run([*compiler, "--target=wasm32-freestanding", "-ffreestanding", "-nostdlib",
                        "-fno-rtti", "-fno-exceptions", "-O2", "-Wl,--no-entry", "-Wl,--export=" + entry,
                        "-I", str(here / "power_mock"), "-I", str(here.parent / "CigaretteAlert1010"),
                        "-I", folder, str(here / (test + ".cpp")), "-o", str(output)], check=True)
        subprocess.run(["node", "-e", runner, str(output), entry], check=True)
