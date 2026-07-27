# HID_USB_UART_HID (HID Emulator & Bridge)

## Overview
This repository implements a complete hardware/software solution for capturing raw Human Interface Device (HID) events from a Host Windows PC, serializing them over a UART (COM port) connection, and emulating those exact HID devices via an STM32 microcontroller acting as a Composite USB Device to a Target PC.

## Workflow

1. **Host PC (HID Bridge Utility)**
   - The user runs the `bridge` command on the Host PC, specifying which HID devices to capture (e.g., Mouse, Keyboard, Gamepad) and the target COM port.
   - The bridge utility registers with the Windows Raw Input API (`WM_INPUT`) to intercept hardware-level events from the selected devices.
   - For mice and keyboards, it registers with `RIDEV_NOLEGACY`, which strictly prevents the Host Windows OS from processing the input (the cursor stops moving, keys stop typing on the host).
   - Raw packets are reformatted into a normalized, framed binary structure.
   
2. **UART Transport**
   - The framed binary packets are streamed over the specified COM port at 115200 Baud (8N1).

3. **STM32 Microcontroller (HID Emulator)**
   - The STM32 receives the framed UART packets via a UART interrupt (using a circular DMA buffer for high reliability).
   - It parses the framing bytes, extracts the `ReportID`, and forwards the raw data payload directly to the USB stack.
   - The STM32 is configured as a Composite USB HID Device, meaning it presents itself to the Target PC as a Keyboard, Mouse, and Gamepad simultaneously.

4. **Target PC**
   - The Target PC receives standard USB HID reports from the STM32 and processes them as if physical hardware was plugged in.

---

## Bridge to STM32 UART Data Format

Data transmitted from the Host Bridge to the STM32 follows a strict binary framing protocol to ensure reliability and synchronization.

### Packet Structure
| Byte 0 | Byte 1 | Byte 2     | Byte 3        | Byte 4 ... 4+N-1 |
|--------|--------|------------|---------------|------------------|
| `0xAA` | `0x55` | `ReportID` | `Length (N)`  | `Payload Data`   |

- **Sync Header**: `0xAA 0x55` is used to align the parser on the STM32 side. If data gets corrupted or out of sync, the parser drops bytes until it sees this header.
- **ReportID**: Specifies the target HID interface on the STM32.
  - `1`: Keyboard (8 bytes payload)
  - `2`: Mouse (4 bytes payload)
  - `3`: Gamepad/Joystick (variable payload)
- **Length**: The number of bytes in the HID Payload Data.
- **Payload Data**: The exact binary report required by the USB HID specification for the specified device type.

### Example Packets
**Keyboard 'A' Key Pressed:**
`AA 55 01 08 00 00 04 00 00 00 00 00`

**Mouse Moved Right:**
`AA 55 02 04 00 0A 00 00`

---

## Implementation Notes & Challenges Solved

### 1. Composite Device Enumeration
By default, the STM32 USB stack only supports a single HID interface. The `usbd_desc.c` and `usbd_hid.c` files were heavily modified to report a Composite USB Device with a Report Descriptor containing multiple top-level collections (Keyboard, Mouse, Gamepad). A crucial part of this implementation was assigning unique Report IDs to each collection so the USB host knows which interface a data packet belongs to.

### 2. Windows LED Set Reports causing USB Stalls
When a keyboard is plugged in, the Windows Host frequently sends a `USBD_HID_REQ_SET_REPORT` via Endpoint 0 to update the Caps Lock / Num Lock LEDs. If the STM32 USB stack does not acknowledge this request, it will respond with a USB `STALL`. Windows interprets this stall as a hardware failure and will silently disable the keyboard interface. A dummy acknowledgment was implemented in `usbd_hid.c` to gracefully accept LED states without stalling the endpoint.

### 3. Dynamic Raw Input Filtering on Windows
The Windows bridge uses `GetRawInputDeviceList`. However, device paths occasionally differ slightly from SetupAPI paths. The filtering logic was updated so that if an exact device path match is not found on startup, the bridge falls back to a dynamic matching system. When a raw event occurs, the bridge queries `GetRawInputDeviceInfoA` and checks if the incoming event's `UsagePage` and `Usage` matches any of our target devices. If so, it dynamically caches the handle and proceeds, ensuring extreme robustness across different Windows environments.

### 4. Stuck Keys on Exit
If the user holds down a key or mouse button on the Host PC and presses `Ctrl+C` to terminate the bridge, the Target PC would be left with a "stuck" key, as it never received the final "key release" report. The bridge's exit handler was updated to explicitly blast empty "All Clear" reports (`0x00` payloads) for the Keyboard, Mouse, and Gamepad right before closing the COM port.
