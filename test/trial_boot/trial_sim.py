"""Offscreen trial-boot regression. Pass the X3 simulator executable and an empty output directory."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import time

if not __debug__:
    raise RuntimeError("Assertions must be enabled")
program = Path(sys.argv[1]).resolve(strict=True)
output = Path(sys.argv[2]).resolve()
output.mkdir(parents=True, exist_ok=True)
prompt = "Keep this firmware?"
confirmed = "TRIAL] Confirmed"
restarted = "Restarting without confirmation"
waiting = "Waiting for decision"
cases = {
    "accept": "1100:SHOT:trial.bmp;1400:ENTER:2300;4400:SHOT:home.bmp;4700:QUIT",
    "back": "1000:BACK",
    "power": "1000:POWER:400",
    "short": "900:ENTER:500;2000:BACK",
    "held": "0:ENTER:3300;4200:BACK",
    "cancel_while_held": "900:ENTER:3000;3100:BACK",
    "failed_mark": "1100:ENTER:2300",
    "sd_failure": "",
    "chord": "900:ENTER:2300;3050:LEFT:400;4200:BACK",
    "bounce": "900:ENTER:2300;3300:RIGHT;4200:BACK",
    "remapped": "1000:LEFT:2200;4150:QUIT",
    "unavailable": "1800:QUIT",
    "normal": "1500:QUIT",
    "timeout": "",
}

def run(name):
    path = output / name
    path.mkdir()
    sd = path / "sd"
    if name == "sd_failure":
        sd.touch()
        sd = sd / "impossible"
    else:
        sd.mkdir()
    if name == "remapped":
        (sd / ".crosspoint").mkdir()
        (sd / ".crosspoint/settings.json").write_text('{"frontButtonConfirm":2,"frontButtonLeft":1}')
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_VIDEO_DRIVER="dummy",
               SDL_RENDER_DRIVER="software", SDL_AUDIODRIVER="dummy",
               CROSSPOINT_SIM_SCREEN_TEXT="1", CROSSPOINT_SIM_SD=str(sd),
               CROSSPOINT_SIM_INPUT_SCRIPT=cases[name])
    env.pop("CROSSPOINT_SIM_TRIAL_BOOT", None)
    if name != "normal":
        env["CROSSPOINT_SIM_TRIAL_BOOT"] = {"failed_mark": "fail", "unavailable": "unavailable"}.get(name, "pending")
    start = time.monotonic()
    with (path / "sim.log").open("w") as log:
        subprocess.run([program], cwd=path, env=env, stdout=log, stderr=subprocess.STDOUT,
                       check=True, timeout=72 if name == "timeout" else 12)
    elapsed = time.monotonic() - start
    text = (path / "sim.log").read_text(errors="replace")
    frames = [line for line in text.splitlines() if "[SIM] SCREEN:" in line]
    if name == "normal":
        assert waiting not in text and confirmed not in text and restarted not in text and frames
    elif name == "unavailable":
        assert any("Boot state unavailable" in line for line in frames)
        assert waiting not in text and "Entering activity: Home" not in text
    elif name == "sd_failure":
        assert "SD card initialization failed" in text and waiting not in text and restarted in text
    else:
        idx = next(i for i, frame in enumerate(frames) if prompt in frame)
        assert idx > 0 and "Revert" in frames[idx] and "Keep" in frames[idx]
        assert waiting in text
        if name in ("accept", "remapped"):
            assert text.count(confirmed) == 1 and restarted not in text
            assert frames[-1] == frames[idx - 1]
        else:
            assert confirmed not in text and restarted in text
            assert ("Could not verify confirmation" in text) == (name == "failed_mark")
        if name == "timeout":
            assert 60 <= elapsed < 65
    print(f"PASS {name} ({elapsed:.1f}s)", flush=True)

with ThreadPoolExecutor(max_workers=4) as pool:
    list(pool.map(run, sys.argv[3:] or cases))
