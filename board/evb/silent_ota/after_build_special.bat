@echo off
echo build_before_special bat

set linker_output_file_name=%1

..\..\..\tool\prepend_header\prepend_header.exe -p "bin\%linker_output_file_name%.bin" -m 2
..\..\..\tool\CompressImage.exe "bin\%linker_output_file_name%_MP.bin"
REM 1>NUL ren "bin\%linker_output_file_name%_MP-*.bin" "bin\%linker_output_file_name%_MP.bin"
REM bash.exe -c "dd if=bin/compressed_%linker_output_file_name%_MP.bin of=bin/compressed_%linker_output_file_name%.bin bs=1 skip=512"
REM del "bin\%linker_output_file_name%_MP.bin"