# Nazwa obrazu: freertos-dev
FROM debian:trixie-slim

# Instalacja narzędzi
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    git \
    cmake \
    gdb \
    tree \
    python3 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

# Pobranie jądra FreeRTOS (raz na zawsze)
RUN git clone --depth 1 https://github.com/FreeRTOS/FreeRTOS-Kernel.git /opt/FreeRTOS-Kernel

# KLUCZOWE: Ścieżka musi być taka sama jak w devcontainer.json!
WORKDIR /workspaces