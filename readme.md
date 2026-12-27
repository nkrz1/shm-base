# shm-base

A minimal base for a Windows kernel driver that talks to user mode through shared memory, with no IOCTL per call.

It contains the boring parts already done: named section creation, mapping on both sides, a kernel worker thread, and a simple request/response protocol. Copy it and add your own commands in the shared header and in `shm::handle_request`.

## Layout

- `common/shm_ipc.h` - section names, `SHM_BLOCK` layout and the data size. Shared by kernel and user mode.
- `km/` - kernel driver. `shm.h` creates `\BaseNamedObjects\shm-base`, maps it, starts the worker thread and cleans all of it on unload. `main.cpp` is only `DriverEntry` / `DriverInitialize` / `UnloadDriver`.
- `um/` - console client. Opens `shm-base`, maps it, sends one echo command and prints the result.

## Protocol

`SHM_BLOCK` fields:

| Field | Writer | Meaning |
| --- | --- | --- |
| `stop` | kernel | set to 1 on unload so the worker exits |
| `request` | user | sequence number, incremented for each call |
| `response` | kernel | set equal to `request` when the command is done |
| `command` | user | command id |
| `status` | kernel | result, 0 = error, 1 = ok in the demo |
| `size` | user / kernel | data length in `data` |
| `data` | both | request and response payload (0x400 bytes) |

Flow:

1. The client fills `command`, `size` and `data`, then sets `request = request + 1`.
2. The kernel worker sees `request != response`, runs `handle_request`, then sets `response = request`.
3. The client waits until `response == request` and reads `status` and `data`.

`yield` / `YieldProcessor` is used in the wait loops. The worker spins while idle, so it uses one core while the driver is loaded.

## Add your own command

1. Add an id in `common/shm_ipc.h`, for example `#define SHM_CMD_MYCMD 2`.
2. Add a branch in `shm::handle_request` in `km/shm.h`, read `size` / `data`, write the answer, set `status`.
3. In `um/main.cpp`, call `shm_call( block, SHM_CMD_MYCMD, input, input_size )`.

Keep `size` at or below `SHM_MAX_DATA`. A larger struct just changes the `sizeof( SHM_BLOCK )` used in both maps.

## Build

Requirements:

- Visual Studio 2022 or newer with the C++ workload
- Windows Driver Kit (WDK) with kernel headers (`km` folder)
- Windows SDK 10.0.28000.0 (or set `WindowsTargetPlatformVersion` in the `.vcxproj` to your installed WDK version)

- Driver: `km\shm-base.vcxproj`, `Release | x64` -> `km\x64\Release\shm-base.sys`
- Client: `um\shm-base-um.vcxproj`, `Release | x64` -> `um\x64\Release\shm-base-um.exe`

The driver `.vcxproj` disables signing and API validation so it builds without a certificate. Sign the `.sys` before loading it.

## Run

1. Sign `shm-base.sys`.
2. Register and start it as a service:
   ```
   sc create shm-base type= kernel binPath= C:\path\shm-base.sys
   sc start shm-base
   ```
3. Run `shm-base-um.exe`.
4. Stop it with `sc stop shm-base`.

## Notes

- The client `.vcxproj` uses toolset `v145`. Change it to `v143` if you use Visual Studio 2022.
- The section is created with a null DACL so any user-mode process can open it by name. Set a real DACL if you need to restrict it.
- The worker uses volatile `LONG` fields on x86-64, so reads and writes are atomic. For bulk data, copy the payload before you set `response` and read it only after `response == request`.
- On unload the driver sets `stop`, waits for the worker, then unmaps the view and closes the section. Unload without waiting causes a bugcheck when the worker touches the freed view.
- Do not write `stop` from user mode while the worker runs.
- This project is for education and research.

## Disclaimer

This project is published for education and research only. I am not responsible for what you do with it. I am not responsible for any ban, ban evasion, damage, data loss, system instability or legal consequence caused by using this code or a modified version of it. You load it on your own machine at your own risk and you are responsible for following the law and the terms of any software or service you use it with.
