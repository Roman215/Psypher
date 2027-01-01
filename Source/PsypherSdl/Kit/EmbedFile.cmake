# Writes a file's bytes as a C++ array: cmake -DNAME= -DFILE= -DOUTPUT= -P EmbedFile.cmake.
file(READ "${FILE}" Hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," Bytes "${Hex}")
string(REGEX REPLACE "((0x..,){32})" "\\1\n\t" Bytes "${Bytes}")
file(WRITE "${OUTPUT}" "#pragma once\n\n// Made by the build from the file itself.\n\ninline constexpr unsigned char ${NAME}[] = {\n\t${Bytes}\n};\n")
