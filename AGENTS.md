# FM-16 repository instructions

## Shipping a FuryDisk

When adding a game, demo or application, include its playable disks in the desktop release and Raspberry Pi disk library by default. Register them in [tools/disks.py](tools/disks.py) in the same change as the program. Update the registry when renaming or retiring a disk.

[tools/release.py](tools/release.py) and [pi/build.py](pi/build.py) both use this registry. Keep the shared list there. The Pi menu discovers the packaged files automatically.

- Produce each disk at `build/<Name>.f32`. Use its exact filename stem, including case, in the registry.
- For a CMake disk, make the default release build produce it and add its name to `CMAKE`.
- For a standalone builder, add one `Scripted` entry to `SCRIPTED` with the repository-relative script path and **all** shipped outputs. For example, Hostile System also builds FurySpeak. Declare required Python imports in `modules` and ensure the build environment can install them.
- Reserve `TEST_ONLY` for test fixtures. Keep generated disks and personal saves out of Git.

### Verification

From the repository root, build the [release targets](BUILDING.md#shipping-a-new-disk) and scripted disks in a clean build directory.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
python3 tools/disks.py build
python3 tools/disks.py check
```

Confirm every new disk appears as `ok` and the check exits successfully. Resolve any unlisted disk or build warning caused by the change. An unlisted disk only prints a note, and a failed script can leave an older copy in place. A successful exit alone does not prove a new disk shipped.
