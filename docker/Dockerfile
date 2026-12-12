FROM debian:trixie-slim

ENV DEBIAN_FRONTEND=noninteractive
ENV FREERTOS_KERNEL_DIR=/opt/FreeRTOS-Kernel
ENV DISPLAY=:99

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    git \
    gdb \
    tree \
    python3 \
    ca-certificates \
    libasound2-dev \
    libx11-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libxi-dev \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    x11-utils \
    xvfb \
    x11vnc \
    novnc \
    websockify \
    openbox \
    && rm -rf /var/lib/apt/lists/*

RUN git clone --depth 1 https://github.com/raysan5/raylib.git /tmp/raylib && \
    cmake -S /tmp/raylib -B /tmp/raylib/build \
        -DBUILD_EXAMPLES=OFF \
        -DGLFW_BUILD_WAYLAND=OFF && \
    cmake --build /tmp/raylib/build -j"$(nproc)" && \
    cmake --install /tmp/raylib/build && \
    rm -rf /tmp/raylib

RUN git clone --depth 1 https://github.com/FreeRTOS/FreeRTOS-Kernel.git /opt/FreeRTOS-Kernel

WORKDIR /workspaces

COPY scripts/start-dev-display.sh /usr/local/bin/start-dev-display
RUN chmod +x /usr/local/bin/start-dev-display

EXPOSE 6080
ENTRYPOINT ["/usr/local/bin/start-dev-display"]
CMD ["bash"]