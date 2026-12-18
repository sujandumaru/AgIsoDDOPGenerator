# Debugging an implement with AOG-TaskController

[AOG-TaskController](https://github.com/AgOpenGPS-Official/AOG-TaskController) is the ISOBUS task
controller for AgOpenGPS. Recent builds from its `develop` branch save every DDOP an implement
uploads, byte for byte. Opening that file in this editor shows exactly what the implement told the
TC, which is the first thing to look at when sections, rates or widths come out wrong.

## Where the files are

Each implement gets a folder named after its ISO NAME as a decimal number, and each distinct pool it
uploads is saved once in its `received` folder, named by a hash of its bytes:

| System | Folder |
|---|---|
| Windows | `%APPDATA%\AOG-TaskController\<client NAME>\received\` |
| Linux | `$XDG_CONFIG_HOME/AOG-TaskController/<client NAME>/received/`, or `~/.config/AOG-TaskController/<client NAME>/received/` |
| macOS | `~/Library/Application Support/AOG-TaskController/<client NAME>/received/` |

AOG-TaskController's log names the file it saved, with the client NAME and the byte count, so you
can tell which file came from which session.

## Opening one

Use **File → Open**. If the pool does not load at the version you pick, the editor tries the other
version by itself.

Then:

* Expand the device in the object tree to see its elements, process data and properties.
* **View → Section Layout** draws the booms and sections across the implement. Wrong offsets or
  widths show up here straight away.
* **Edit → Check for Errors** lists what a TC may reject or read differently, such as two device
  elements with the same element number.

Two pools that should be the same but have different file names differ somewhere in their bytes.
Opening both side by side is the quickest way to find out where.

## Reporting a problem

If the DDOP looks right but AOG-TaskController still handles the implement wrongly, attach the
`.ddop` file and AOG-TaskController's log to an issue in its repository. If the editor shows the
pool wrongly, open an issue [here](https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues)
instead.
