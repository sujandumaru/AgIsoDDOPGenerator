# Firmware loader example

A small sprayer ECU that takes a DDOP from the editor all the way to a task controller. It includes the header that **File → Export as C/C++** writes, hands the pool to AgIsoStack++'s TC client, and answers the TC using the header's named element numbers and DDIs instead of numbers typed by hand.

| File | What it is |
| --- | --- |
| `generated/example_ddop.h` | `examples/EXAMPLE.ddop` exported as C/C++ at TC version 3. Don't edit it, export it again |
| `firmware_loader.cpp` | Loads the exported pool, puts the sprayer's NAME in it and starts the TC client |
| `sprayer.cpp` | The sprayer's 16 sections, rate and tank, read and written by the TC through the header's constants |
| `main.cpp` | The program for a real CAN bus |
| `self_test.cpp` | Runs the sprayer against AgIsoStack++'s TC server in one process, on a virtual bus |

## From the editor to the header

1. Open your DDOP in AgIsoDDOPGenerator and fix anything **Edit → Check for Errors** reports.
2. Choose **File → Export as C/C++**, pick the TC version your task controllers speak, and save the header next to your firmware. Its file name becomes the prefix of every name in it, so `example_ddop.h` gives `EXAMPLE_DDOP_DATA`, `EXAMPLE_DDOP_DET_BOOM_ELEMENT`, `EXAMPLE_DDOP_DPD_TARGET_RATE_DDI` and so on.
3. Export again whenever the DDOP changes. The header doesn't update itself; the size and CRC-32 in its first comment show which pool it holds. In this repository, the `firmware_loader_header_up_to_date` test fails if `generated/example_ddop.h` no longer matches `examples/EXAMPLE.ddop`.

## From the header to the TC client

The DDOP's device object carries the NAME of the ECU that uploads it, and AgIsoStack++'s TC client checks that it matches the NAME the ECU claims on the bus. A NAME includes the unit's identity number, which is different on every unit you build, so the editor can't know it. `make_pool_for_client()` in `firmware_loader.cpp` deals with that at startup: it loads the exported bytes, sets the device object's NAME to the client's, and writes the pool again. Every other byte stays as exported, which `self_test.cpp` checks.

```cpp
std::vector<std::uint8_t> pool; // The client reads it while it runs, so keep it alive
make_pool_for_client(sprayerECU->get_NAME(), pool);
client->configure(pool.data(), static_cast<std::uint32_t>(pool.size()), 1, 16, 0, true, false, false, false, true);
```

If every unit claims the same NAME, set that NAME on the device in the editor before you export, and you can hand the header's bytes to the client directly with `configure(EXAMPLE_DDOP_DATA, EXAMPLE_DDOP_SIZE, ...)`.

The example uses the pointer overload of `configure()` on purpose. Up to at least AgIsoStack++ d29e670, the overload that takes a `std::shared_ptr<std::vector<std::uint8_t>>` stops partway through the pool upload.

In the value callbacks, compare against the header's constants, so a renumbered element in the editor needs only a new export:

```cpp
if ((EXAMPLE_DDOP_DET_BOOM_ELEMENT == elementNumber) && (EXAMPLE_DDOP_DPD_SETPOINT_WORK_STATE_1_16_DDI == ddi))
{
	// The TC switched sections on or off
}
```

## Building

The example builds on its own, the way a firmware project would, against the AgIsoStack++ submodule of this repository. Run these from the repository root after `git submodule update --init --recursive`:

```sh
cmake -S examples/firmware_loader -B build-firmware-loader -DCMAKE_BUILD_TYPE=Release
cmake --build build-firmware-loader
ctest --test-dir build-firmware-loader --output-on-failure
```

To build against an AgIsoStack++ that is installed instead, add `-DAGISOSTACK_DIR=`. The default CAN drivers are SocketCAN on Linux, PEAK PCAN-Basic on Windows and MacCAN PCBUSB on macOS, each with VirtualCAN for the self test. Pick others with `-DCAN_DRIVER=`, using AgIsoStack++'s driver names; `-DCAN_DRIVER=None` builds the program with no driver, which is only useful to check that it compiles.

## The self test

`firmware_loader_self_test` starts a task controller from AgIsoStack++'s `TaskControllerServer` and the sprayer on two channels of one VirtualCAN bus inside the same process, so it needs no hardware. It checks that:

- the sprayer claims an address, connects and has its pool activated
- the pool the TC receives is the exported one with only the NAME changed
- the TC can switch sections 1 to 8 on and set the target rate
- the TC reads back the condensed work state, the actual rate and the work state it expects

## Running it on a CAN bus

On Linux, a virtual SocketCAN interface lets you try it against AgIsoStack++'s own TC server example, or a task controller such as AOG-TaskController:

```sh
sudo modprobe vcan
sudo ip link add dev vcan0 type vcan
sudo ip link set up vcan0
./build-firmware-loader/firmware_loader --interface vcan0
```

Then start a task controller on `vcan0` in another terminal. To use AgIsoStack++'s TC server example:

```sh
cmake -S submodules/agisostack -B build-agisostack -DBUILD_EXAMPLES=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-agisostack --target TaskControllerServerExample
./build-agisostack/examples/task_controller_server/TaskControllerServerExample --interface vcan0
```

The loader prints a line when the TC has activated its pool, and another whenever the TC changes the sections or the target rate. On a real bus, pass your interface name, such as `can0`. On Windows and macOS, the program opens the first PCAN USB channel.
