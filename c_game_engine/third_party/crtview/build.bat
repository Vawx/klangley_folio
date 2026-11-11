@echo off

IF NOT DEFINED clset (call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat")

set exe_name="crtview"
set build_options=
set debug_flags=/Od /Zi /EHsc /MTd
set compile_flags=-nologo %debug_flags% 

set lib_paths=/libpath:..\lib
set link_win32=User32.lib winmm.lib kernel32.lib gdi32.lib shell32.lib msvcrtd.lib libcpmtd.lib
set link_gl=opengl32.lib glew32.lib glew32s.lib SDL2.lib SDL2main.lib
set link_flags=/link %link_win32% %link_gl% /NODEFAULTLIB:LIBCMTD /SUBSYSTEM:CONSOLE

set include_dir=/I ../source/ /I ../include/
set core=../source/main.c

@echo on
@echo %time%
@echo off

if not exist build mkdir build
pushd build
cl %build_options% %compile_flags% %core% %include_dir% %link_flags% %lib_paths% /out:%exe_name%.exe
copy ..\data\* . >NUL
popd


