# ESP32-S3-CAM browser test

PlatformIO project for checking an ESP32-S3-CAM module from a browser.

## Flash

1. Connect the board through a 3.3 V USB-UART adapter.
2. Hold `GPIO0` / `BOOT` to `GND`.
3. Reset or power-cycle the board.
4. Upload:

```powershell
pio run -t upload
```

5. Remove `GPIO0` from `GND` and reset the board.

## Open in browser

By default the firmware connects to your router only. If router Wi-Fi fails, it
starts a fallback access point:

- SSID: `ESP32-S3-CAM`
- Password: `12345678`
- URL: `http://192.168.4.1:8080`

If the router IP printed in Serial Monitor does not open, connect your computer
or phone directly to the `ESP32-S3-CAM` Wi-Fi network and open
`http://192.168.4.1:8080`. To keep the direct access point enabled all the time,
set `ENABLE_DIRECT_AP = true` in `src/main.cpp`.

The web UI is protected with HTTP Basic Auth:

- User: `camadmin`
- Password: `ChangeThisCameraPassword123!`

Change `HTTP_AUTH_PASSWORD` in `src/main.cpp` before exposing the camera through
router port forwarding.

The page has snapshot and MJPEG stream buttons. It does not capture a frame
automatically on page load; press `Snapshot` first. The camera stays in standby
after boot and is initialized only while `/capture` or `/stream` is running.
After the first snapshot, the camera stays warm until `Stop` is pressed, so the
next snapshots should be faster. Serial Monitor prints `Capture served in ... ms`
for timing checks.
The default profile is `USE_NATIVE_JPEG_CAMERA = false`, which uses RGB565/QVGA
frames with software JPEG conversion for the original camera sensor. For a
compatible OV2640, set `USE_NATIVE_JPEG_CAMERA = true` to enable native JPEG
capture.
Useful debug endpoints:

- `http://192.168.4.1:8080/health`
- `http://192.168.4.1:8080/pins`
- `http://192.168.4.1:8080/capture`
- `http://192.168.4.1:8080/stream`

## If camera init fails

Open Serial Monitor:

```powershell
pio device monitor -b 115200
```

If you see `Camera init failed`, edit `include/camera_pins.h`. The exact HW-679
camera GPIO mapping is not reliably documented, so the project keeps all camera
pins in one file.

To connect to your own Wi-Fi instead of the access point, fill `STA_SSID` and
`STA_PASSWORD` in `src/main.cpp`.
