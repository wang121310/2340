# [OPEN] ble-connect-fail

## Symptom
- `ttc_ble_peripheral` can advertise, but central devices cannot connect successfully.

## Scope
- Project: `board/evb/ttc_ble_peripheral`
- Platform: RTL8762C SDK

## Hypotheses
1. The peripheral receives the connect event, then immediately disconnects because connection state is still mishandled elsewhere.
2. The peripheral never reaches a valid connected state because GAP/GATT initialization is incomplete or fails at runtime.
3. The central connects, but pairing/security policy rejects the link and triggers an early disconnect.
4. The firmware is still entering a nonstandard mode or error path after advertising starts, so connectable advertising is visible but connection handling is not active.
5. Connection parameters or whitelist/filter policy are misconfigured, causing the controller or host stack to reject the connection attempt.

## Plan
- Add runtime instrumentation only.
- Capture logs for advertising start, connect state change, disconnect cause, and security events.
- Reproduce once and decide the minimal fix based on evidence.
