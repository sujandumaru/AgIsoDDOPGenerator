# Using a DDOP in your implement's firmware

This walks through getting a DDOP from the editor into an implement that uses
[AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus)'s task controller client.
Any other TC client that accepts a binary pool works the same way.

## 1. Build the pool

Start from **File → New**, or open `examples/EXAMPLE.ddop` and change it. Give every device
element its own element number: the TC addresses process data by element number and DDI, and those
two numbers are what your firmware's callbacks receive.

Run **Edit → Check for Errors** until it reports no errors, and read the warnings. Then
**File → Save as → Version 3**, unless every TC you target is version 4 (see
[TC version 3 or 4](../README.md#tc-version-3-or-4)).

## 2. Put the bytes in your firmware

On an ECU with a file system you can read the `.ddop` file at start-up. On a microcontroller,
compile the bytes in. `xxd` (part of Vim, or the `xxd` package on Debian and Ubuntu) turns the file into a C array:

```
xxd -i sprayer.ddop > sprayer_ddop.h
```

That gives `unsigned char sprayer_ddop[]` and `unsigned int sprayer_ddop_len`. Re-run it whenever
you save the pool again, or have your build system do it. A built-in **File → Export as C/C++** is
being worked on.

## 3. Hand the pool to the TC client

`TaskControllerClient::configure` takes the bytes directly. The client uploads them unchanged, so
the TC version you saved at is the one the TC receives.

```cpp
#include "isobus/isobus/isobus_task_controller_client.hpp"
#include "sprayer_ddop.h"

static bool on_value_request(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t &value, void *)
{
	// Fill in the current value for this element number and DDI
	return false;
}

static bool on_value_command(std::uint16_t elementNumber, std::uint16_t ddi, std::int32_t value, void *)
{
	// The TC set a value, for example a section on or off
	return false;
}

void start_task_controller_client(isobus::TaskControllerClient &tcClient)
{
	tcClient.configure(sprayer_ddop,
	                   sprayer_ddop_len,
	                   1, // booms supported
	                   16, // sections supported
	                   16, // position based control channels
	                   false, // documentation
	                   false, // TC-GEO without position based control
	                   false, // TC-GEO with position based control
	                   false, // peer control assignment
	                   true); // implement section control
	tcClient.add_request_value_callback(on_value_request, nullptr);
	tcClient.add_value_command_callback(on_value_command, nullptr);
	tcClient.initialize(true);
}
```

Match the options to what your implement really does; the TC reads them as promises. The element
numbers and DDIs your callbacks compare against are the ones shown in the editor's object tree.

If you would rather have AgIsoStack++ lower the pool's version to match the TC it finds, deserialize
the bytes into a `DeviceDescriptorObjectPool` with `deserialize_binary_object_pool` and pass that to
the `configure` overload that takes the pool object instead.

## More

* AgIsoStack++'s [Task Controller Basics](https://agisostack-plus-plus.readthedocs.io/en/latest/Tutorials/Task%20Controller%20Basics.html)
  and [Task Controller Client](https://agisostack-plus-plus.readthedocs.io/en/latest/Tutorials/Task%20Controller%20Client.html)
  tutorials explain the TC side and build a pool in code.
* To see what a TC actually received from your implement, see
  [Debugging an implement with AOG-TaskController](debugging-with-aog-tc.md).
