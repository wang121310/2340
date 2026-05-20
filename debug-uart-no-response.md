# [OPEN] Debug Session: uart-no-response

## Symptoms
- BLE still advertises.
- BLE cannot connect reliably.
- UART AT commands receive no reply.
- Software reset appears ineffective.

## Hypotheses
1. UART RX callback no longer reaches `ttcCmd_atDecode()`, so AT commands are received electrically but not parsed.
2. `ttcCmd_atRsp()` is not executing or its transmit buffer/length is corrupted, so replies are never sent.
3. BLE task/event loop is alive enough to advertise but is blocked or inconsistent after startup, preventing connection completion and AT handling.
4. Reset path schedules reset but never reaches the reset execution point because command processing/response flow is interrupted.
5. Recent interface cleanup left an initialization/order issue so UART, BLE, and command state are not fully ready when normal mode starts.

## Evidence Plan
- Instrument normal-mode startup sequence.
- Instrument UART RX callback entry and AT decode result.
- Instrument AT response send path.
- Instrument BLE connect/disconnect/io message path.
- Instrument reset scheduling and reset execution path.

## Status
- Session opened.
- Instrumentation added to:
  - `TTCGroup/src/ttc_main.c`
  - `TTCGroup/src/ttc_cmd.c`
  - `TTCGroup/src/ttc_ble.c`
- Awaiting runtime evidence from rebuild and reproduction.
