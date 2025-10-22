idf.py build
idf.py -p /dev/xxxx -b 115200 --toolchain-prefix xtensa-esp32s3-elf- --make
idf.py --target esp32s3 ./build/project-name.elf'