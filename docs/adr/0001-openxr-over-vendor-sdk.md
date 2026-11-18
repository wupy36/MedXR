# ADR 0001: OpenXR through the engine's generic XR API, no vendor SDK in core

**Status:** accepted

## Context
The posting asks for systems "independent of OS and changing XR vendor hardware". Vendor SDKs (Meta XR, Pico) add
features but couple input, tracking and packaging to one headset family.

## Decision
- All MedXR modules use only the engine's OpenXR plugin via `UHeadMountedDisplayFunctionLibrary` and Enhanced Input.
- Hand input is abstracted behind `IMedXRInputSource`; the interactor picks a source per hand per frame.
- Vendor-only features (passthrough, foveation) go behind a small interface in a separate module, never in `MedXRCore`.

## Consequences
- Adding Pico, a PCVR headset, or a custom HID device (e.g. a fluoroscopy controller) is one new input source class.
- We give up vendor conveniences (e.g. Meta's hand mesh, passthrough) unless added behind an interface.
- OpenXR builds its action sets from Enhanced Input mapping-context *assets* at session start, so input assets must
  exist on disk (created by the bootstrap script); the controller source falls back to raw keys until they do.
