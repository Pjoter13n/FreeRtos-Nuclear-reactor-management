# FreeRTOS reactor simulator

## Start the Debian container

Start Docker Desktop (or the Docker Engine) first. From this repository's root:

```sh
# Generate container files, build the image, and compile the Linux target.
bash tools/freertos-container.sh build .

# Start the simulator interactively. Enter operator commands followed by Enter.
bash tools/freertos-container.sh run .
```

`run` builds the image if needed. Stop the simulator with Ctrl+C. The first
build needs internet access to download Debian and, unless the kernel is already
in the project, FreeRTOS-Kernel.

The script generates the Dockerfile, Compose file, Linux Makefile, and
`REPORT.txt` under the ignored `build/freertos-container/` directory. To
generate these files without building, run:

```sh
bash tools/freertos-container.sh init .
```

## Reuse with another FreeRTOS project

Pass the target project directory to the same script:

```sh
bash /path/to/FreeRtos-Nuclear-reactor-management/tools/freertos-container.sh build /path/to/another-project
```

The initializer detects Windows APIs and excludes unguarded Windows-only source
files from the Linux build. It does not translate those APIs or overwrite the
project's existing Windows `Makefile`; review the generated `REPORT.txt` and
provide POSIX implementations where needed. On Windows, `build` also invokes
the target project's root `Makefile`; on other hosts it builds the Linux target
only. Set `FREERTOS_KERNEL_REF` to choose a FreeRTOS-Kernel branch or tag
(default: `main`).
