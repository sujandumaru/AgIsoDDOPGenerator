# AgIsoStack DDOP Generator

## Overview

This program allows you to create, save, load, and edit ISO11783 device descriptor object pools (DDOP) for use with communicating with an ISOBUS task controller.

It is written in C++ and is based on the DDOP objects from [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus), with a simple GUI created with [Dear ImGui](https://github.com/ocornut/imgui) on SDL3 and OpenGL 3.

When used in combination with AgIsoStack (or any other TC client), it provides an easy way to visualize your DDOP, build a binary version of it, and easily deserialize it back into C++ objects if you want to interact with a DDOP in your own application.

![Main Screen Image](docs/images/example1.png)

### Features

* Supports dynamically editing any DDOP or creating one from scratch
* Compatible with both TC version 3 and 4, and detects which one a file uses when opening it
* Opens a DDOP passed on the command line, so it can be registered as your `.ddop` handler
* Basic object pool error checking to help you find errors before loading onto a TC
* Saves DDOPs as `.ddop` by default and still opens `.iop` DDOPs from 1.2.0 and earlier (the extension is a convention; ISO 11783 only defines the binary layout)
* Exports the same pool as an ISOXML `TASKDATA.XML`
* Exports the pool as a C/C++ header that firmware can include, with named constants for its object IDs, element numbers and DDIs
* Comes with `agisoddop`, a command-line tool that checks, describes and converts DDOPs for scripts, CI and firmware builds
* Looks each DDI up in the ISO 11783-11 data dictionary and shows its name next to the number
* Completely free and open source alternative to many paid products!

### Using it

**File → New** starts an empty DDOP and asks for your device information; **File → Open** loads an existing one. `EXAMPLE.ddop`, `EXAMPLE_V4.ddop` and `TASKDATA.XML` in [examples/](examples/) are there to open and poke at; the XML goes in through **File → Import ISOXML**.

**File → Import ISOXML** reads the device description in an ISOXML TASKDATA.XML, and asks you to pick a device if the file holds several. **File → Save** then asks for a new file name, as it writes a binary DDOP.

The left pane is the object tree, and whatever you select in it is edited in the right pane. **Create Object** adds a device element, process data, property or value presentation, and a device element gains children by referencing objects that already exist.

**Edit → Check for Errors** serializes the pool and reports what a task controller would reject, including device elements that share an element number. **File → Save** writes the binary DDOP, and **File → Export as ISOXML** writes the same pool as a TASKDATA.XML.

### Using a DDOP in firmware

**File → Export as C/C++** writes the pool as a plain C99 header that C and C++ code can include. It holds the binary pool, byte for byte what **Save** writes at the version you pick, plus its size, TC version and CRC-32, the device's structure and localization labels, and a constant for every object ID, device element number and DDI. The constants are named from the designators, and the header's file name is the prefix of every name, so `sprayer_ddop.h` gives names such as:

```c
#include "sprayer_ddop.h"

SPRAYER_DDOP_DATA                  /* the binary pool, SPRAYER_DDOP_SIZE bytes */
SPRAYER_DDOP_DET_BOOM_ID           /* object ID of the device element "Boom" */
SPRAYER_DDOP_DET_BOOM_ELEMENT      /* its element number */
SPRAYER_DDOP_DPD_ACTUAL_RATE_DDI   /* DDI of the process data "Actual Rate" */
```

With AgIsoStack++, hand the bytes to the TC client with `configure(SPRAYER_DDOP_DATA, SPRAYER_DDOP_SIZE, ...)`, and use the constants in your value request and value command callbacks. A designator with no ASCII letters or digits, such as `%`, is named by its object ID, and objects whose names would clash all get their object ID added, such as `SPRAYER_DDOP_DET_SECTION_30_ID`. The header doesn't update itself, so export it again after every change to the DDOP; the size and CRC-32 in its comment make an old one easy to spot.

### Command line

`agisoddop` is shipped next to the editor and runs the same code with no window, so a script, a CI job or a firmware build can use it:

```
agisoddop check sprayer.ddop                  # report errors and warnings
agisoddop info sprayer.ddop                   # device, labels, object counts and DDIs
agisoddop export-c sprayer.ddop sprayer_ddop.h
agisoddop to-isoxml sprayer.ddop TASKDATA.XML
agisoddop from-isoxml TASKDATA.XML sprayer.ddop --device 2
```

`--tc-version 3` or `4` sets the version to write the output at, and the one to try first when reading; a DDOP that is not valid at that version is read at the other one, as **File → Open** does. Without it, `export-c` and `to-isoxml` keep the version the DDOP was read at and `from-isoxml` writes version 4. `export-c --prefix NAME` overrides the prefix taken from the header's file name, `check --strict` fails on warnings too, and `from-isoxml` needs `--device N` when the file holds more than one device. `agisoddop --help` lists every option.

The exit code is 0 on success, 1 when `check` finds an error (or a warning with `--strict`), 2 for a wrong command line, and 3 when a file can't be read, isn't a valid DDOP or ISOXML file, or can't be written.

To keep the `.ddop` file as the source of truth in a CMake firmware project, include `AgIsoDDOPGenerator.cmake` from the release package (or from `cmake/` here) and let the build export the header:

```cmake
include(path/to/AgIsoDDOPGenerator.cmake)
agisoddop_export_c_header(my_firmware DDOP sprayer.ddop HEADER sprayer_ddop.h
                          TC_VERSION 3)
```

The header is exported again whenever the DDOP changes, and its folder is added to the target's include path. `PREFIX` sets the names' prefix. The helper finds `agisoddop` on the `PATH`; set `AGISODDOP_EXECUTABLE` to its full path otherwise.

### TC version 3 or 4

A DDOP file does not record which task controller version it was built for. **File → Open** asks which version to read it as, and **Save As** asks which version to write.

Both versions encode every object the same way, except the device object:

|  | Version 3 | Version 4 |
|---|---|---|
| Device object | ends after the localization label | adds an extended structure label (up to 32 bytes) |
| Designators | up to 32 bytes | up to 128 bytes |

ISO 11783-10 caps a designator at 32 characters in either version, and this editor enforces neither limit. Saving at version 3 does not shorten a designator you typed while editing at version 4, so keep them short yourself. If a file will not open at the version you picked, open it again at the other one.

Save at version 3 unless every TC you target is version 4. AgIsoStack lowers the version to match the server only when your client hands it the deserialized pool object; a client that uploads the saved bytes sends them unchanged, and a version 3 TC does not expect the extra device object bytes.

### Releases

Prebuilt binaries for Windows, Linux and macOS 11+ (Apple Silicon) are attached to every [release](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/releases).

The Linux binary has SDL3 built in and links OpenGL dynamically:

```
sudo apt install libgl1 libopengl0
```

The file dialogs (Open, Import ISOXML, Save as, Export as ISOXML, Export as C/C++) need `xdg-desktop-portal` (GNOME and KDE ship it) or `zenity`.

The Linux archive also carries a desktop entry, a MIME definition and the application icon. Install
them to open a DDOP by double-clicking it:

```
sudo install -Dm644 agisoddopgenerator.desktop /usr/share/applications/agisoddopgenerator.desktop
sudo install -Dm644 agisoddopgenerator.xml /usr/share/mime/packages/agisoddopgenerator.xml
sudo install -Dm644 agisoddopgenerator.svg /usr/share/icons/hicolor/scalable/apps/agisoddopgenerator.svg
sudo install -Dm644 agisoddopgenerator.svg /usr/share/icons/hicolor/scalable/mimetypes/application-x-iso11783-ddop.svg
sudo install -Dm755 AgIsoDDOPGenerator /usr/local/bin/AgIsoDDOPGenerator
sudo update-mime-database /usr/share/mime
sudo update-desktop-database /usr/share/applications
sudo gtk-update-icon-cache /usr/share/icons/hicolor
xdg-mime default agisoddopgenerator.desktop application/x-iso11783-ddop
```

The second icon copy is the one file managers look up by MIME type. The last four commands come from
the `shared-mime-info`, `desktop-file-utils`, `libgtk-3-bin` and `xdg-utils` packages.

`cmake --install` installs the same files under `${CMAKE_INSTALL_PREFIX}/share` and does not refresh
the caches.

A `.ddop` file is recognized by its name. A `.iop` DDOP saved by an earlier version is recognized by
its `DVC` header instead, because
[AgIsoVirtualTerminal](https://github.com/Open-Agriculture/AgIsoVirtualTerminal) pools use that
extension too. Pools starting with another object are not recognized.

Windows and macOS have no installer or app bundle yet, so pass the file on the command line.

The macOS binary is unsigned, so Gatekeeper quarantines it on download. Clear the quarantine flag:

```
xattr -dr com.apple.quarantine AgIsoDDOPGenerator
```

### Compilation

This project is built with CMake.

Make sure you have all the dependencies installed.

```
sudo apt install cmake build-essential libgl1-mesa-dev libxext-dev libx11-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxss-dev libxtst-dev libdbus-1-dev
```

Clone the repo. The submodules are not optional - if you already cloned without them, run `git submodule update --init --recursive`:

```
git clone https://github.com/Open-Agriculture/AgIsoDDOPGenerator.git --recurse-submodules
```

Then compile with CMake:

```
cd AgIsoDDOPGenerator
cmake -S . -B build
cmake --build build
```

Then run `./build/AgIsoDDOPGenerator`, or `./build/agisoddop` for the command-line tool.

### Community

Bug reports and feature requests belong in [Issues](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues). For everything else, the Open-Agriculture community is on [Discord](https://discord.gg/uU2XMVUD4b) and [Telegram](https://t.me/+kzd4-9Je5bo1ZDg6).

### License

MIT, see [LICENSE](LICENSE). Contributions are welcome under the [code of conduct](CODE_OF_CONDUCT.md).
