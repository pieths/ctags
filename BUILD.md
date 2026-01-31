# Building Ctags + Jansson with Visual Studio:

## Setup Powershell dev environment

```powershell
& 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64
```

## Building Jansson JSON Library with Visual Studio

### 1. Get the Source
- **Download:** https://github.com/akheron/jansson/releases (v2.15.0)
- **Or clone:** `git clone https://github.com/akheron/jansson.git`

If cloning, checkout this commit/tag:

```
commit 4a9a6db73d5dc553164992e87426502ab2d54512 (HEAD -> master, tag: v2.15.0, origin/master, origin/HEAD)
```

### 2. Prerequisites
- **CMake** (3.x+) from https://cmake.org/download/
- **Visual Studio** with C++ workload

### 3. Build Commands

```powershell
cd D:\tools\ctags\repo\jansson
mkdir build
cd build

# Generate VS project (adjust generator for your VS version)
cmake -G "Visual Studio 17 2022" -A x64 -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_C_FLAGS_RELEASE="/MT /O2 /Oi /Ot /GL /DNDEBUG" -DCMAKE_EXE_LINKER_FLAGS_RELEASE="/LTCG" -DCMAKE_STATIC_LINKER_FLAGS_RELEASE="/LTCG" ..

# Build
cmake --build . --config Release
```

**VS Generator names:**
- VS 2022: `"Visual Studio 17 2022"`
- VS 2019: `"Visual Studio 16 2019"`
- VS 2017: `"Visual Studio 15 2017"`

### 4. Useful Options
| Option | Description |
|--------|-------------|
| `-DJANSSON_BUILD_SHARED_LIBS=ON` | Build DLL instead of static lib |
| `-A x64` or `-A Win32` | Architecture (VS 2019+) |

### 5. Output Files
- **Static build:** `build/lib/Release/jansson.lib`
- **Headers needed:** `build/include/jansson.h` + `build/include/jansson_config.h`

## Building Ctags with Jansson

`cd` into the root of the Ctags repo. Use this command:

```cmd
nmake -f mk_mvc.mak WITH_JANSSON=yes JANSSON_LIB_DIR=D:\tools\ctags\repo\jansson\build\lib\Release JANSSON_INCLUDE_DIR=D:\tools\ctags\repo\jansson\build\include
```

Or for a clean rebuild:

```cmd
nmake -f mk_mvc.mak clean
nmake -f mk_mvc.mak WITH_JANSSON=yes JANSSON_LIB_DIR=D:\tools\ctags\repo\jansson\build\lib\Release JANSSON_INCLUDE_DIR=D:\tools\ctags\repo\jansson\build\include
```

`ctags.exe` should now be in the root of the repo.

# Testing column number output

Run the following commands from the root of the ctags repo.

```powershell
.\GenerateTagFiles.ps1 -SourceDirectory D:\cs\src\media -OutputDirectory D:\tools\ctags\tags
.\verify_tag_columns.exe D:\tools\ctags\tags > column_results.txt
```
