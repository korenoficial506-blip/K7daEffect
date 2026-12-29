#!/bin/bash
# Compila el instalador de un plugin con llvm-mingw.
# Uso: ./build.sh "K7da Tune" Tune 1.0 "ruta/K7da Tune.vst3 (el archivo de adentro)" LEEME.txt carpeta-de-licencias ["nota al desinstalar"]
set -e
cd "$(dirname "$0")"
CXX=${CXX:-x86_64-w64-mingw32-clang++}; RC=${RC:-x86_64-w64-mingw32-windres}
N="$1"; W="$2"; V="$3"; DLL="$4"; LEE="$5"; LIC="$6"; NOTA="${7:-Si lo quieres de vuelta, toca Volver a instalar.}"; D="build/$W"; mkdir -p "$D"

printf '#pragma once\n#define P_NAME "%s"\n#define P_WORD "%s"\n#define P_VER "%s"\n#define P_NOTA "%s"\n' "$N" "$W" "$V" "$NOTA" > "$D/prod.h"
cp "$DLL" "$D/plugin.bin"; cp "$LEE" "$D/leeme.txt"; cp "$LIC/RedHatFont-OFL.txt" "$LIC/VST3-SDK.txt" "$LIC/stb_truetype.txt" "$D/"; cp src/manifiesto.xml src/icono.ico "$D/"
cat > "$D/i.rc" <<R
1 ICON "icono.ico"
1 24 "manifiesto.xml"
101 RCDATA "plugin.bin"
102 RCDATA "leeme.txt"
103 RCDATA "RedHatFont-OFL.txt"
104 RCDATA "VST3-SDK.txt"
105 RCDATA "stb_truetype.txt"
1 VERSIONINFO
FILEVERSION ${V//./,},0,0
PRODUCTVERSION ${V//./,},0,0
FILEOS 0x40004
FILETYPE 0x1
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "080a04b0"
    BEGIN
      VALUE "CompanyName", "K7da (@swaggkoda)"
      VALUE "FileDescription", "Instalador de $N"
      VALUE "FileVersion", "$V"
      VALUE "InternalName", "Instalar $N"
      VALUE "OriginalFilename", "Instalar $N.exe"
      VALUE "ProductName", "$N"
      VALUE "ProductVersion", "$V"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x080a, 1200
  END
END
R
(cd "$D" && $RC i.rc -O coff -o i.o)
$CXX -std=c++17 -O2 -msse2 -fno-math-errno -fno-trapping-math -fno-exceptions -fno-rtti -fno-threadsafe-statics -DNDEBUG -I"$D" -Wall -Wno-psabi -Wno-misleading-indentation -Wno-unused-function -Wno-cast-function-type \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -s -static -mwindows src/instalador.cpp "$D/i.o" -o "build/Instalar $N.exe" -luser32 -lgdi32 -lshell32 -lole32
ls -l "build/Instalar $N.exe"
