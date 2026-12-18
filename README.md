# AgIsoStack DDOP Generator

A free, open source editor for ISOBUS device descriptor object pools (DDOPs), for Windows, Linux and macOS.

![The editor with the example sprayer open: the object tree on the left and the selected boom on the right](docs/images/editor.png)

## Overview

Every ISOBUS implement that works with a task controller (TC) describes itself with a DDOP: a binary list of its device elements (the implement, its booms, sections and products), the process data each one reports or accepts, and how those values are shown. The implement uploads it when it connects, and the TC uses it to log, map and control the implement. ISO 11783-10 defines the format.

This program lets you create, open, check and edit a DDOP without writing code, and save it as the binary file an implement uploads. It is written in C++ and uses the DDOP objects from [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus), with a GUI made with [Dear ImGui](https://github.com/ocornut/imgui) on SDL3 and OpenGL 3.

It is for implement and firmware developers who need a DDOP for their ECU, for [AgOpenGPS](https://github.com/AgOpenGPS-Official/AgOpenGPS) and [AOG-TaskController](https://github.com/AgOpenGPS-Official/AOG-TaskController) users who want to see what an implement sent, and for anyone learning how ISOBUS task control describes a machine.

### Quick start

Download the build for your system from the [releases page](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/releases) (setup notes are under [Releases](#releases)), or [build it yourself](#compilation). Then pick the path that fits you:

* **Building implement firmware:** start from **File → New** or open `examples/EXAMPLE.ddop`, run **Edit → Check for Errors** and save. [Using a DDOP in your implement's firmware](docs/firmware.md) shows how to load the saved bytes with AgIsoStack++.
* **Debugging an implement on AOG-TaskController:** open the DDOP that AOG-TaskController saved when the implement connected. [Debugging an implement with AOG-TaskController](docs/debugging-with-aog-tc.md) says where to find it and what to look at.
* **Learning how a DDOP works:** open `examples/EXAMPLE.ddop`, a sprayer with one 16-section boom, and expand it in the object tree. AgIsoStack++'s [Task Controller Basics](https://agisostack-plus-plus.readthedocs.io/en/latest/Tutorials/Task%20Controller%20Basics.html) tutorial explains what each object is for.

![Expanding the example sprayer's boom in the object tree and opening its Section Layout](docs/images/tour.gif)

**View → Section Layout** draws the sections across the implement, and **Edit → Check for Errors** lists what a TC would reject or read differently:

![The Section Layout window showing the example boom's 16 sections](docs/images/section-layout.png)

![A Check for Errors report warning that two device elements share element number 1](docs/images/check-for-errors.png)

Have you loaded a DDOP from this editor on a real terminal or TC? Please [open an issue](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues) saying which one and which software version, so others know what works.

### Features

* Supports dynamically editing any DDOP or creating one from scratch
* Compatible with both TC version 3 and 4, and detects which one a file uses when opening it
* Opens a DDOP passed on the command line, so it can be registered as your `.ddop` handler
* Basic object pool error checking to help you find errors before loading onto a TC
* Saves DDOPs as `.ddop` by default and still opens `.iop` DDOPs from 1.2.0 and earlier (the extension is a convention; ISO 11783 only defines the binary layout)
* Exports the same pool as an ISOXML `TASKDATA.XML`
* Looks each DDI up in the ISO 11783-11 data dictionary and shows its name next to the number
* Completely free and open source alternative to many paid products!

### Using it

**File → New** starts an empty DDOP and asks for your device information; **File → Open** loads an existing one. `EXAMPLE.ddop`, `EXAMPLE_V4.ddop` and `TASKDATA.XML` in [examples/](examples/) are there to open and poke at; the XML goes in through **File → Import ISOXML**.

**File → Import ISOXML** reads the device description in an ISOXML TASKDATA.XML, and asks you to pick a device if the file holds several. **File → Save** then asks for a new file name, as it writes a binary DDOP.

The left pane is the object tree, and whatever you select in it is edited in the right pane. **Create Object** adds a device element, process data, property or value presentation, and a device element gains children by referencing objects that already exist.

**Edit → Check for Errors** serializes the pool and reports what a task controller would reject, including device elements that share an element number. **File → Save** writes the binary DDOP, and **File → Export as ISOXML** writes the same pool as a TASKDATA.XML.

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

The file dialogs (Open, Import ISOXML, Save as, Export as ISOXML) need `xdg-desktop-portal` (GNOME and KDE ship it) or `zenity`.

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

Then run `./build/AgIsoDDOPGenerator`.

### Community

Bug reports and feature requests belong in [Issues](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues). For everything else, the Open-Agriculture community is on [Discord](https://discord.gg/uU2XMVUD4b) and [Telegram](https://t.me/+kzd4-9Je5bo1ZDg6).

### License

MIT, see [LICENSE](LICENSE). Contributions are welcome under the [code of conduct](CODE_OF_CONDUCT.md).
