# AgIsoStack DDOP Generator

## Overview

This program allows you to create, save, load, and edit ISO11783 device descriptor object pools (DDOP) for use with communicating with an ISOBUS task controller.

It is written in C++ and is based on the DDOP objects from [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus), with a simple GUI created with [Dear ImGui](https://github.com/ocornut/imgui) on SDL3 and OpenGL 3.

When used in combination with AgIsoStack (or any other TC client), it provides an easy way to visualize your DDOP, build a binary version of it, and easily deserialize it back into C++ objects if you want to interact with a DDOP in your own application.

![Main Screen Image](docs/images/example1.png)

### Features

* Supports dynamically editing any DDOP or creating one from scratch
* Compatible with both TC version 3 and 4, and detects which one a file uses when opening it, showing it in the title bar
* Opens a DDOP dropped onto the window, and keeps a list of recent files
* A Summary window that lists what a DDOP holds, and a read-only mode for looking without changing anything
* Opens a DDOP passed on the command line, so it can be registered as your `.ddop` handler
* Basic object pool error checking to help you find errors before loading onto a TC
* Saves DDOPs as `.ddop` by default and still opens `.iop` DDOPs from 1.2.0 and earlier (the extension is a convention; ISO 11783 only defines the binary layout)
* Exports the same pool as an ISOXML `TASKDATA.XML`
* Looks each DDI up in the ISO 11783-11 data dictionary and shows its name next to the number
* Completely free and open source alternative to many paid products!

### Using it

**File → New** starts an empty DDOP and asks for your device information; **File → Open** loads an existing one, and so does dropping a `.ddop` file onto the window. **File → Open Recent** lists the last ten files you opened or saved. `EXAMPLE.ddop`, `EXAMPLE_V4.ddop` and `TASKDATA.XML` in [examples/](examples/) are there to open and poke at; the XML goes in through **File → Import ISOXML**.

**File → Import ISOXML** reads the device description in an ISOXML TASKDATA.XML, and asks you to pick a device if the file holds several. **File → Save** then asks for a new file name, as it writes a binary DDOP.

The left pane is the object tree, and whatever you select in it is edited in the right pane. **Create Object** adds a device element, process data, property or value presentation, and a device element gains children by referencing objects that already exist.

**Edit → Check for Errors** serializes the pool and reports what a task controller would reject, including device elements that share an element number. **File → Save** writes the binary DDOP, and **File → Export as ISOXML** writes the same pool as a TASKDATA.XML.

### Looking inside a DDOP

The editor is also a quick way to see what a DDOP holds, including one that a task controller received from an implement. Open it, or drop it onto the window, and turn on **Edit → Read Only** so nothing changes by accident; the title bar shows the file name, the TC version it was read as and `[read-only]`.

**View → Summary** lists the device information and labels, how many objects of each kind the pool has, its booms, sub-booms and sections with their total width, and every DDI it uses with its name from the data dictionary. **Copy as text** puts the same list on the clipboard, ready to paste into an issue or a forum post.

[AOG-TC](https://github.com/AgOpenGPS-Official/AOG-TaskController) keeps every DDOP a client uploads, byte for byte, as `<client NAME>/received/<hash>.ddop` in its folder, where the client NAME is written as a decimal number. Drop one of those files onto the window to see what the implement sent.

### TC version 3 or 4

A DDOP file does not record which task controller version it was built for. **File → Open** reads it at whichever version gives back exactly the same bytes, trying version 4 before version 3, and shows the result in the title bar. If that guess is wrong, **File → Open as** reads it at the version you pick. **Save As** asks which version to write.

Both versions encode every object the same way, except the device object:

|  | Version 3 | Version 4 |
|---|---|---|
| Device object | ends after the localization label | adds an extended structure label (up to 32 bytes) |
| Designators | up to 32 bytes | up to 128 bytes |

ISO 11783-10 caps a designator at 32 characters in either version, and this editor enforces neither limit. Saving at version 3 does not shorten a designator you typed while editing at version 4, so keep them short yourself. If a file will not open at the version you picked with **Open as**, the editor tries the other one.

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

### Running in a browser

The editor can also be built with [Emscripten](https://emscripten.org/) as a web page, so it can be used with nothing installed. It needs WebGL 2, which current Chrome, Firefox and Safari have.

```
emcmake cmake -S . -B web-build -DCMAKE_BUILD_TYPE=Release
cmake --build web-build --target AgIsoDDOPGenerator
python3 -m http.server -d web-build
```

Then open http://localhost:8000/AgIsoDDOPGenerator.html. The page has to be served over HTTP, opening the file directly does not work.

In the browser, File > Open and Import ask for a file from your computer, and Save, Save As and the exports hand the file to the browser as a download. You can also drag a file onto the page. Open Recent and Quit are not shown, and there is no CAN connection.

The `Web` workflow builds the page on every push to `main` and on pull requests. To publish it with GitHub Pages, a repository admin sets Settings > Pages > Source to GitHub Actions and adds a repository variable `WEB_PAGES_DEPLOY` with the value `true`. Until then the workflow only builds the page and keeps it as an artifact.

### Community

Bug reports and feature requests belong in [Issues](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues). For everything else, the Open-Agriculture community is on [Discord](https://discord.gg/uU2XMVUD4b) and [Telegram](https://t.me/+kzd4-9Je5bo1ZDg6).

### License

MIT, see [LICENSE](LICENSE). Contributions are welcome under the [code of conduct](CODE_OF_CONDUCT.md).
