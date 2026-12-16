Bench-only OTA target. Same 1.0.6 source as firmware/stable, compiled with Flash Mode DIO because the
bench ESP32 (GigaDevice c8/4016 flash) boot-loops on QIO images ("Failed to set QIE bit").
Installed chambers poll firmware/stable/manifest.json and never read this folder.
