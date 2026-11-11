@echo off

IF NOT DEFINED clset (call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat")

set exe_name="bt_platform"
set build_options=

set debug_flags=/Zi /EHsc

set compile_flags=-nologo %debug_flags%

set lib_paths=/libpath:..\lib
set link_win32=User32.lib winmm.lib kernel32.lib gdi32.lib shell32.lib 
set link_flags=/link %link_win32% 

set include_dir=/I ../source/ /I ../include/
set core=../source/bt_platform_entry.c ../source/bt_array.c ../source/bt_assert.c

if not exist build mkdir build
pushd build
cl %build_options% %compile_flags% %core% %include_dir% %link_flags% %lib_paths% /out:%exe_name%.exe
copy ..\data\* . >NUL
popd