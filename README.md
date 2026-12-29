# Client/Server Remote Administration in C — Academic Project

A Linux systems & networking project written in C for educational purposes. It
demonstrates a modular TCP client/server architecture, hardware introspection
with `libudev`, and a user-space `readdir()` hook loaded via `ld.so.preload`.

> **Educational use only.** This is university coursework built to study system
> programming, the TCP wire protocol, `libudev`, and `LD_PRELOAD` interception.
> Run it only on machines and virtual machines you own or are authorized to test.

## Architecture

Three binaries are produced by the `Makefile`:

| Binary | Role |
| --- | --- |
| `server` | Interactive CLI (list dir, get/put/delete file, list devices) listening on TCP `8080`. |
| `client` | Resident agent that connects back to the server and executes local operations. |
| `process_hider.so` | `LD_PRELOAD` library that hooks libc `readdir()` to hide a named process from `ps`/`top`/`htop`. |

## Layout

```
include/   Headers: protocol, server, client, commands, config macros
src/       Implementation: protocol framing, sockets, command handlers, process hider
serverMain.c / clientMain.c   Entry points
malware/   Debian packaging skeleton (control, postinst, systemd unit, ld.so.preload)
```

## Protocol

TCP (`SOCK_STREAM`) with length-prefixed framing: each string/chunk is preceded
by a 4-byte `uint32_t` length in network byte order (`htonl`). Files transfer in
4096-byte chunks terminated by a zero-length marker. Device enumeration uses a
category tag per device and a `CAT_END` sentinel.

## Build

```bash
make            # builds server, client, process_hider.so
make clean
```

The `client` target links against `libudev` (`-ludev`).

## Documentation

See the accompanying technical documentation (PDF) for a full walkthrough of the
protocol, the `libudev` pipeline, and the `readdir` hook.
