# Find your Picos when Wi-Fi addresses change

The [phone bridge](https://github.com/kortorder/simplecontroller-pico-wifi-bridge) and the [chair bridge](https://github.com/kortorder/omni2-pico-xbox-joystick) can now find each other after a router changes a local address. The iPhone can also find its phone bridge. Each feature is optional.

| Setup | What to use |
| --- | --- |
| One Pico and an iPhone | Build phone firmware 0.25.1 with `--app-discovery`. In [Simple Controller for iPhone 1.0.18 (57)](https://github.com/kortorder/simplecontroller-ios), enter the **phone** Pico’s Wi-Fi ID once. [iPhone steps](https://github.com/kortorder/simplecontroller-pico-wifi-bridge#connect-an-iphone) |
| Two Picos sharing the right stick | Build chair firmware 0.1.7 with the relay and chair discovery enabled. Give the phone bridge the **chair** Pico’s Wi-Fi MAC when building. Use phone LEFT and chair RIGHT on the Xbox Adaptive Controller. [Two-board setup](https://github.com/kortorder/simplecontroller-pico-wifi-bridge/blob/main/docs/CHAIR_RIGHT_STICK_RELAY.md) |
| [Android preview 0.24.1-preview10](https://github.com/kortorder/simplecontroller-android/releases/tag/v0.24.1-preview10) or manual connection | Enter the current **phone** Pico IPv4 address on SCX2 port 42736. The optional board-to-board discovery works independently. |
| Chair only | Continue using standard Bluetooth Mouse 2 mode. No app, Wi-Fi credentials or other Pico is required. |

Use the same trusted local network and allow local client communication. Let both sticks rest at center during connection. If the camera keeps turning from phone input, center the phone stick before using the chair. Nudge mappings can still be set to Off for joystick-only use.

These are **source downloads**. A builder prepares each board for the owner's network. Never share private firmware, Wi-Fi settings, pairing records or backups. Earlier standalone, fixed-address, USB trigger and experimental connection options remain available.

The two boards were previously checked together with actual iPhone and chair movements on a Mac USB host. Host tests simulate address changes and lost connections. Check the finished setup in Xbox Accessories before playing. The optional analog circuit, Cronus Zen and PlayStation routes each require separate physical verification.

Both [iPhone](https://github.com/kortorder/simplecontroller-ios) and [Android](https://github.com/kortorder/simplecontroller-android) include a guide and Support. See the [connection FAQ](https://github.com/kortorder/simplecontroller-ios/blob/main/FAQ.txt), [videos](https://github.com/kortorder/simplecontroller-ios/releases) and [free Windows/Mac receiver](https://github.com/kortorder/simplecontroller-ios/blob/main/receiver/README.md). Computer play uses receiver software without either Pico. Windows uses a virtual Xbox controller driver. Mac translates inputs into keyboard and mouse actions.
