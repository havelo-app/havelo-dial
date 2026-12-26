# Espressif's virtual ESP32-S3, to test the firmware and the install page without a dial.
FROM --platform=linux/amd64 debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends xz-utils libslirp0 libgcrypt20 libglib2.0-0 libpixman-1-0 libsdl2-2.0-0 zlib1g && rm -rf /var/lib/apt/lists/*
ADD --checksum=sha256:0eecb2a34a5586c0e59110f77b9343b7b336e82fdb0e1a30e1dc1bab8a547e35 https://github.com/espressif/qemu/releases/download/esp-develop-9.2.2-20260417/qemu-xtensa-softmmu-esp_develop_9.2.2_20260417-x86_64-linux-gnu.tar.xz /tmp/qemu.tar.xz
RUN tar -xJf /tmp/qemu.tar.xz -C /opt && rm /tmp/qemu.tar.xz
ENTRYPOINT ["/opt/qemu/bin/qemu-system-xtensa"]
