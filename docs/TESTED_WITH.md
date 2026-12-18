# Tested with

This page records which task controllers have accepted a DDOP made or edited with AgIsoDDOPGenerator, and where
the checks in **Edit → Check for Errors** that come from real task controller behaviour are written down.

## Results

No results have been reported yet. A row means someone uploaded the DDOP to that task controller and saw what the
Result column says; it says nothing about other software versions.

| Terminal or TC | TC software version | TC version (3 or 4) | DDOP used | Result | Date |
|---|---|---|---|---|---|

### Adding a result

Open an issue or a pull request with one new row:

* **Terminal or TC:** the make and model, or the software (for example AgOpenGPS's task controller).
* **TC software version:** as the terminal shows it.
* **TC version:** the version the TC announces, which is the version to save the DDOP at.
* **DDOP used:** a file in [examples/](../examples/), or a short description of your own pool.
* **Result:** what happened: activated, rejected with an error code, sections not controlled, and so on.
* **Date:** when you tried it.

Leave out anything you can't share, such as a customer's pool or a serial number.

## Checks that come from task controller behaviour

Most of **Check for Errors** follows ISO 11783-10 directly. The warnings below are about what task controllers
do with a pool that is valid but incomplete, so each one names where that behaviour is written down.

| Warning | Why it matters | Source |
|---|---|---|
| The pool has changed since it was opened, but its structure label is the same | A TC that stores the old pool under that label keeps using it, or refuses to activate the new one | ISO 11783-10, as [AgIsoStack++'s TC client](https://github.com/Open-Agriculture/AgIsoStack-plus-plus/blob/main/isobus/src/isobus_task_controller_client.cpp) applies it: it logs that an update must carry a new structure label, skips the upload when the TC already has the label, and decodes the activation error for a different pool under the same label |
| Sections, but no process data to switch them | AgOpenGPS's task controller finds no section control method and controls no sections | [AOG-TaskController](https://github.com/AgOpenGPS-Official/AOG-TaskController/blob/develop/src/task_controller.cpp), `MyTCServer::activate_object_pool`: it looks for DDI 290 to 305, a settable DDI 161 to 176 or a settable DDI 141 |
| Condensed work states that don't cover every section | Sections past the last condensed DDI can't be switched or reported through it | ISO 11783-11 definitions of DDI 161 to 176 and 290 to 305: each holds 16 sections of the element that carries it |
| A section with no working width | AgOpenGPS's task controller adds up section widths for the implement width and the worked area, so the section counts as 0 mm | AOG-TaskController [`src/app.cpp`](https://github.com/AgOpenGPS-Official/AOG-TaskController/blob/develop/src/app.cpp) and `src/task_controller.cpp`; widths come from DDI 67, 70 or 68 through AgIsoStack++'s `DeviceDescriptorObjectPoolHelper` |

A new warning of this kind goes in only with a source: a clause of ISO 11783, or a task controller whose behaviour
is published. Results in the table above can be a source too.
