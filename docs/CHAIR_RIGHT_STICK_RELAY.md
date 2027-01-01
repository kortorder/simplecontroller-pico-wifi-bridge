# Optional Wi-Fi relay for both right-stick controls

The XAC routes each side USB device's primary stick to that side. With devices
in both side ports, it ignores the secondary stick of a dual-stick device.
Therefore the phone Pico on LEFT can send RX/RY correctly while the chair Pico
on RIGHT prevents those phone axes from reaching the Xbox. This is specified on
pages 15–16 of Microsoft's [XAC input specification 1.6](https://assets.xboxservices.com/assets/b8/05/b8055a56-827c-48f8-b8ec-2c7aa66ef069.pdf?n=xbox-adaptive-controller-input-device-specification_1.6_Finalpdf.pdf).

Use the phone Pico in LEFT and the chair Pico in RIGHT. Your phone sends all
controls to the phone Pico. It continues to provide the left stick, buttons
and triggers, and sends a separate copy of just the right-stick movement to
the chair Pico. The chair Pico supplies the Xbox right stick. Leaving both
sticks centered for a moment after connecting lets the relay start safely.

## Set up both discovery paths

### Phone Pico to chair Pico

Use [chair bridge 0.1.7](https://github.com/kortorder/omni2-pico-xbox-joystick#optional-shared-right-stick-017) and phone bridge 0.25.1.

1. Build the chair firmware with `-DOMNI_PHONE_RELAY=ON`, `-DOMNI_CHAIR_DISCOVERY=ON` and the private Wi-Fi header described in the chair guide. For both boards, use the same trusted local network.
2. Find the chair **Pico’s Wi-Fi MAC** in the router device list. This differs from the joystick’s Bluetooth address and the phone Pico’s Wi-Fi MAC.
3. Add `--chair-mac` followed by that address in six colon-separated pairs to the phone Pico’s private build. Choose the left XAC port. Add `--app-discovery` if you also want the iPhone to find the phone Pico automatically.
4. Connect the phone Pico on the left and the chair Pico on the right. Let both sticks center, connect the app to the phone Pico and test each stick separately. Center the phone stick to return control to the chair.

This 0.25.1 compile-only example enables both features using a made-up MAC
and placeholder credentials. Use the private build instructions to prepare an
image for your own boards.

```sh
python3 bridge/firmware/build_private.py --mode compile-only \
  --chair-mac 02:00:01:02:03:04 --app-discovery --sdk /path/to/pinned-sdk \
  --tools /path/to/pinned-tools --output /private/tmp/new-build
```

For your own device, use the [private build instructions](../bridge/firmware/README.md).
Keep the private firmware and configuration on your computer. Both boards must
be on the same trusted local network with peer communication enabled. No router
reservation or port forwarding is needed for the two boards to find one another.
The app always connects to the **phone Pico** on UDP 42736. The chair Pico
receives only right-stick movement from that board.

Discovery begins when the app connects and arms the phone Pico. A 32-byte
SCRD v1 broadcast asks for exactly one chair. The response must come from a
local unicast address on port 42737, echo a fresh random value and identify
the requested station. Only a single matching address within the 500 ms
window is accepted. Conflicting results are discarded. These identifiers help
avoid accidental connections on a trusted network and can be imitated.
Probes never carry controls, acquire a session or redirect active replies.

If no answer arrives, the phone repeats the search at most every two seconds,
alternating broadcasts with directed checks when a prior address is available.
A short app restart after a clean stop may use one immediate directed check
of the last healthy address. A missed handshake, expired relay or change in
the local network starts a new search. A held drag made during a loss cannot
resume on its own. Let go or tap Center sticks, wait a moment and try again.

For a fixed-address chair build, use `--chair-relay-address <IPv4>` alone.
If both flags are provided, the address is a hint only and still requires
a matching discovery reply. Omitting both flags preserves standalone XAC.
XInput and the relay are separate options.

### iPhone to phone Pico

Build the phone bridge with `--app-discovery` or set `-DSC_APP_DISCOVERY=ON`
in CMake. This optional feature works independently of the chair relay.
On iPhone 1.0.18 (57), open **Bridge menu → Bridge settings**. Choose **SCX2** on port **42736**, turn on **Find my Pico automatically**, enter the **Phone Pico Wi-Fi ID**, then tap **Save and connect**. Use the Wi-Fi MAC of the phone bridge here. Allow Local Network access and keep the sticks centered during reconnection. [Find the ID or connect manually](../README.md#connect-an-iphone).

The bridge advertises `_scx2._udp.local.` using Bonjour on multicast UDP 5353.
Its instance name starts with `SCX2-` followed by 12 uppercase station MAC
hex digits. The hostname is `scx2-<12 lowercase hex digits>.local.` and the
TXT record is `v=1`. The responder announces the new IPv4 address after DHCP
changes. Bonjour identifies a candidate on the local network. The normal SCX2
session and neutral USB handshake are still required before controls activate.

After the address changes, automatic reconnection requires the paired Pico to
resolve successfully through Bonjour. A saved IPv4 address may now belong to
another device. If discovery fails, check that all three devices are on the
same trusted local network and that the Wi-Fi allows local multicast, broadcasts
and communication between clients. Guest isolation and some VPNs can prevent
this. No public ports need to be opened. Device names and MAC addresses are
visible on the LAN and can be imitated.

For a manual connection, turn off **Find my Pico automatically** if present.
With the app disconnected, use `python3 bridge/tools/discover.py` from the
phone bridge repository on a Mac on that network. Identify your phone Pico
and enter its current IPv4 address and port 42736. This also works with older
companions and builds without Bonjour.

To check the advertisement offline, run
`bash bridge/run-app-discovery-checks.sh /path/to/pinned-sdk` from the phone
bridge repository. This exercises the pinned lwIP responder, a simulated DHCP
change, radio shutdown and restart. Verify the actual iPhone and Xbox separately.

### How control passes between devices

The relay build requests `CYW43_NONE_PM` after enabling station mode so Wi-Fi
power-save buffering does not delay camera packets beyond the short lease.
This setting is confined to the optional relay build. If the SDK rejects it,
the relay stays unavailable while the phone's ordinary app connection and USB
outputs continue. Successful setup does not by itself prove reliable latency;
the two-board radio bench and Xbox checks are still required.

The chair gives a nonzero phone right stick priority. When the phone right
stick is centered, current chair motion supplies the right stick. Inputs are
not added together, avoiding cancellation or doubled camera motion. A phone
stick intentionally configured to stay in position continues to take priority
until centered or released. The existing chair nudge setting and Bluetooth
pairing must be retained by its additive update.

## Relay contract and fault behavior

- The chair receives SCX2 format 2 on UDP 42737. The app protocol stays unchanged.
- STATE contains only axes 2 and 3. Buttons, hat, left stick and trigger fields are
  neutral. The chair rejects other formats and noncamera output fields.
- Each connection uses a fresh random session and the chair's boot/challenge.
  Its first STATE is neutral. Replies are accepted only from the validated
  address and port and matching session, boot, challenge and sequence.
- The phone copies only an armed upstream receiver's actual USB-completed
  state. A new upstream session or USB epoch invalidates the old source.
- Heartbeats are sent every 50 ms. A missing ACK for 250 ms causes STOP and a fresh neutral arm.
  Old held camera input cannot resume until the phone source is seen centered.
- A neutral source update cannot be coalesced away by another press. Upstream
  retirement, suspend, radio stop and USB failure invalidate the relay and try
  to send STOP immediately. If transmission is impossible, the chair's 250 ms
  lease removes the phone source. Live physical-chair motion remains available.
- The ordinary phone receiver retains its one-second lease. In the combined worst case
  where app packets stop and the later relay STOP is lost, camera source expiry
  is bounded by 1.25 seconds plus USB/loop service latency. Do not describe this as a one-second
  end-to-end bound. USB faults retain the existing neutral/disconnect recovery.
- Relay ACK is produced by the chair only after the corresponding source
  generation is carried in an actual combined USB completion. The app's
  existing ACK still confirms the phone Pico's USB completion; its Connected
  indicator does **not** certify successful delivery to the second Pico.

Host tests cover the real codec/receiver, wrong/stale replies, release ordering,
timeout/rearm, source generations, short/default leases, and the real phone
main-loop integration. These tests and cross-builds do not establish Wi-Fi and
Omni2 Bluetooth coexistence latency or Xbox behavior. Those require the two
physical Picos and a final Xbox test. The optional Zen XInput path is preserved;
if used later with phone camera control, build `--xinput-right-stick phone`,
not the earlier exclusive-chair `external` variant.
