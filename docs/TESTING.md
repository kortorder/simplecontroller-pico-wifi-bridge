# Verify the source

The host checks use Python 3 and Clang with address/undefined-behavior sanitizers. Run from the repository root on macOS. The discovery and configuration-form checks bind only to local loopback and use synthetic data. These commands do not flash a board or send traffic to one.

```sh
set -e
export PYTHONDONTWRITEBYTECODE=1
bash bridge/run-checks.sh
bash bridge/run-listener-checks.sh
bash bridge/run-radio-startup-checks.sh
bash bridge/run-mcp4251-checks.sh
python3 bridge/tests/private_build_checks.py
python3 bridge/tests/configure_wifi_checks.py
bash bridge/run-discovery-checks.sh
bash bridge/run-chair-relay-checks.sh
bash bridge/run-xinput-device-checks.sh
# Set SC_DEPS as in the Mac build guide, with Pico SDK 2.3.1 in its sdk folder.
bash bridge/run-app-discovery-checks.sh "$SC_DEPS/sdk"
```

| Suite | Result from this standalone source |
| --- | --- |
| SCX2 codec, receiver, USB lifecycle and HID | 59 checks |
| Proportional transport and fake backend | 50 checks |
| USB trigger codec, negotiation, both-port HID mapping and lifecycle | 85 checks |
| UDP listener retry | 8 checks |
| Startup, live stall and retirement stall | USB triggers, connection stalls, relay radio recovery, low-power failures and stale input rejection |
| MCP4251 SPI/lease and gate/IRQ shim | 96 driver and 12 adapter checks |
| Build validation and local Wi-Fi form | 18 build and 14 form tests |
| Shared right stick | 240 relay assertions and 532 automatic relay checks, including simulated address changes |
| Bonjour | 909 lwIP checks across five simulated address changes, plus 36 startup and integration checks |
| XInput | 104 protocol and 34 driver checks using a simulated host |
| Discovery | 12 tests, including local UDP receiver exchange |

The pinned Apple Silicon toolchain also cross-built the RP2040 USB-only and MCP4251 variants from the public source with synthetic compile-only configuration. The tests can inspect a requested pressure or simulated hardware operation. Actual pressure at the XAC jack, XAC button mapping and live Xbox gameplay need their own physical checks.

The format-4 suite rejects partial trigger fields and mismatched capability values, checks all ten shared golden packets, preserves legacy/proportional vectors, verifies exact left/right XAC USB slot mapping and exercises neutral-first, STOP, lease expiry, USB loss, overflow, old-session and late-callback cases. The loopback peer exposes `hid_reports` for companion tests to inspect each complete 10-byte HID report, including transient LT/RT states. No host check substitutes for confirming X1/X2 assignments and release behavior on Xbox Accessories.
