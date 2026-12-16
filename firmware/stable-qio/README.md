Fallback only. Same 1.0.6 source as firmware/stable, built with Flash Mode QIO (the Arduino IDE default and the
1.0.5 field setting). firmware/stable ships the DIO build that passed the bench OTA test; this QIO build could not be
run on the bench board (its flash rejects QIO). Installed units never read this folder unless someone sets this URL:
https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/main/firmware/stable-qio/manifest.json
