# Product

<!-- impeccable:product-schema 1 -->

## Platform

desktop (Windows-only native Qt app; not web/ios/android)

## Stack

C++17, Qt 6.9 **Widgets** (not QML, not web/Electron), CMake. Layout lives in `.ui` files (Qt Designer), theme in code (`src/ui/tketheme.cpp`, QSS generated from tokens). Class prefix `Tke`. Chosen by the user; low RAM use is a top priority.

## Users

A close group of friends (about 4-5 people who know each other) who talk by voice and text while gaming or hanging out. Turkish speakers. Not a public product. The person who starts a chat becomes the host; everyone else joins by typing the host's address.

## Product Purpose

A small Discord / Google-Meet-like voice and text chat for friends that needs no separate server install and no accounts: one app, whoever clicks "Sohbet başlat" hosts the room from their own PC. Success is friends talking reliably over the internet with low latency, low RAM, and no network setup beyond (ideally automatic) port forwarding.

## Positioning

The host's own machine is the server (listen-server): no cloud, no account, no subscription, no Tailscale-style extra tool. Light native app instead of a web/Electron one.

## Operating Context

- Host opens the room; router port 45454 (TCP chat, UDP voice) is opened automatically via UPnP when available, otherwise manually; CGNAT breaks it and is detected as a warning.
- Optional room password (challenge-response, password never sent). Chat and voice traffic itself is not encrypted yet.
- Voice: 16 kHz mono, Opus ~24 kbit/s, host relays UDP, speech detection with adjustable threshold, echo cancellation and denoise (SpeexDSP), selectable mic/speaker.
- Windows 11, headphones recommended; mic privacy permission must be granted.

## Capabilities and Constraints

- Done: text chat, voice rooms, mute/deafen, UPnP, room password, device selection, settings window, glass theme with frameless rounded window, notification sounds, protocol version check, update notice (GitHub Releases), Windows ZIP distribution.
- Undecided / not done: message history (SQLite), tray icon, real backdrop blur (Windows 11 Acrylic/Mica), file/image sharing, TLS, host migration, automatic (self-installing) updates, camera and screen sharing.
- Language: Turkish only. The English `.ts` translation file exists but is intentionally unused for now.
- Platform: Windows only. No mobile, macOS or Linux planned.
- Host leaving ends the chat; host upload bandwidth limits voice participants.

## Brand Commitments

- Name: **Talkie** (Turkish-friendly wordplay chosen by the user); class prefix `Tke`.
- Visual direction the user has made binding: **liquid-glass** look with large radii (cards 2rem / 32px), own frameless rounded window chrome, palette `#0b0b0c` / `#ffffff` / accent `#c6f432`, fonts **Manrope** (UI) and **Yellowtail** (logo only). Full values live in `DESIGN.md` and `src/ui/tketheme.cpp`.

## Evidence on Hand

- Working app and automated tests under `tests/` (relay, mixer, Opus, echo cancellation, UPnP with a fake router, room password).
- No real-device or real-network voice testing yet; no user feedback, screenshots or usage data. Do not fabricate any.

## Product Principles

- Friends first: setup should feel like opening a room, not administering a server.
- Light on resources: native Widgets, small memory footprint, no heavy runtime.
- Works behind home routers without the user understanding them: automate (UPnP), and when it fails say plainly why and what to do.
- Voice reliability beats feature count: latency, echo and dropouts matter more than extras.
- Safe by default for a private group: room password available, no data leaves the group.

## Accessibility & Inclusion

No product-specific standard established. Keyboard operation of the main flow (join, send, leave) and readable contrast on the glass surfaces are sensible baselines but not yet confirmed requirements.
