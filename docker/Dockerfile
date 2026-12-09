FROM debian:trixie-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    git \
    ca-certificates \
    tree \
&& rm -rf /var/lib/apt/lists/* \
&& apt-get clean

# Pobranie jądra FreeRTOS (zawiera port POSIX/Linux w portable/ThirdParty/GCC/Posix)
RUN git clone --depth 1 https://github.com/FreeRTOS/FreeRTOS-Kernel.git /opt/FreeRTOS-Kernel

WORKDIR /workspace
