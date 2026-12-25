![Nothing X in preview mode showing sample readings for CMF Buds Pro 2](assets/preview.png)

# Nothing X for Omarchy

An unofficial native Qt Quick desktop controller for **CMF Buds Pro 2 (B172)**. It uses BlueZ and a local Bluetooth Classic control socket. No account, web service or background daemon is required by the app. It follows Omarchy’s theme, window rounding and language, with English, Danish and Arabic included.

## Connect

1. Press **Super + Space**, type **Nothing X**, and open it. If your buds are already connected in Omarchy, the app requests their settings automatically.
2. For first use, put both earbuds in the open charging case and hold its setup button for two seconds, as shown in the [Buds Pro 2 manual](https://manuals.plus/m/737d42fcad2aec3f1d4cbdd9735bdf72761bbc17725ccddd0a94e7eed32869c8.pdf).
3. Choose **Search for buds**, check the address, and choose **Pair and connect**. For a known pair, choose **Connect**.

Choose **Preview controls** on the pairing screen or run `nothingx --demo` for a silent, interactive preview. Its readings are examples. Exiting discards all simulated device changes. The six artwork swatches only change the app’s illustration and that choice is saved locally.

## Controls

- **Sound** switches between cancellation, transparency and off. Use low, mid, high or adaptive cancellation. Choose from six EQ presets, adjust the three custom bands from −6 to +6 dB, and set Ultra Bass and spatial audio.
- **Controls** assigns actions to the left bud, right bud and Smart Dial, including dial rotation and in-call presses. Tap and hold applies to both buds.
- **Device** covers in-ear detection, low lag, dual connection, LDAC, paired hosts, firmware version, an ear tip fit test and a locator for each earbud. Changing LDAC or dual connection can interrupt playback. The Linux audio stack negotiates the active codec separately.
- **Battery** shows each bud and the case. A dash means the buds have not supplied a reading. Open the case with the earbuds inside and press **R** to request an update.

**Remove both earbuds before using the locator.** The app sends a stop command after ten seconds, when you press Stop or when you close the dialog. A lost Bluetooth connection can interrupt that command. Keep the earbuds out of your ears until the sound has stopped.

## Keyboard

| Key | Action |
| --- | --- |
| 1, 2, 3 | Sound, Controls, Device |
| Space | Connect or cycle noise modes when a control does not have keyboard focus |
| N, T, O | Noise cancellation, transparency, off |
| D | Smart Dial |
| R | Refresh readings or retry the connection |
| P | Enter preview while disconnected, or leave preview |
| Ctrl+Z, Ctrl+Shift+Z | Undo or redo a setting in this session |
| ? | Show shortcuts |
| Esc | Close the dialog |
| Q | Quit |

## Compatibility and testing

**Bluetooth connected** means Omarchy sees the buds connected. The app opens a separate connection for settings and battery readings. If you see **Controls unavailable**, close other earbud controllers, including Nothing X on your phone, and select **Retry controls** or press **R**. This leaves the Bluetooth pairing and audio connection alone.

The app recognizes the CMF Buds Pro 2 Bluetooth name or local alias. If the buds were renamed, restore the CMF name or give them the local alias `CMF Buds Pro 2`. It requests the Nothing control service through the [BlueZ Profile API](https://bluez.readthedocs.io/en/latest/profile-api/) and falls back to RFCOMM channel 15 on the B172. Unavailable settings remain disabled. Settings are read back after writes. Firmware installation still requires the official mobile app.

Testing used simulated devices and published B172 packet captures. This build has **not** been verified with physical earbuds. See [Nada’s B172 observations](https://github.com/arslanovngc/nada/blob/415eb848461126d9576febfbf8bd11ddcdc83b44/VERIFIED.md) and [NOTICE](NOTICE) for protocol references and artwork credits. The MIT license covers the app code. The bundled CMF product renders belong to their respective rights holders.

## Build and install locally

On Omarchy, the build uses a C++17 compiler, CMake, Qt 6 with Quick Controls, SVG and D-Bus, and BlueZ development files. Install missing packages with `omarchy pkg add base-devel cmake qt6-base qt6-declarative qt6-svg bluez-libs dbus`. Bluetooth use also needs a running BlueZ service and a Bluetooth Classic adapter.

```sh
bin/test
cmake --install build --prefix "$HOME/.local"
```

The test suite drives the real window offscreen, emulates BlueZ on a private D-Bus, and checks the Bluetooth transport with a socket pair. No Bluetooth hardware is needed for the tests.
