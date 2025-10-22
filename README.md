```sh
export IDF_PATH='/Users/rhyanz46/esp/esp-idf'
export IDF_PYTHON_ENV_PATH=/Users/rhyanz46/.espressif/python_env/idf5.4_py3.12_env
source /Users/rhyanz46/.espressif/python_env/idf5.4_py3.12_env/bin/activate
```

```shell
 python $IDF_PATH/tools/idf.py --help
```

```shell
python $IDF_PATH/idf.py build
python $IDF_PATH/idf.py -p /dev/xxxx -b 115200 --toolchain-prefix xtensa-esp32s3-elf- --make
python $IDF_PATH/idf.py --target esp32s3 ./build/project-name.elf'
```

see https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/tools/idf-py.html

or more simple using idf extension on your vscode and run `IDF configure` 