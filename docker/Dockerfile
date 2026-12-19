# Optional build environment. Usage: docker build --build-arg XPACK_SHA256=<hash from the xPack release page> -t dso-build -f docker/Dockerfile .
FROM debian:12-slim
ARG XPACK_URL=https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/download/v14.2.1-1.1/xpack-arm-none-eabi-gcc-14.2.1-1.1-linux-x64.tar.gz
ARG XPACK_SHA256
RUN apt-get update && apt-get install -y --no-install-recommends make python3 gcc libc6-dev curl ca-certificates xz-utils && rm -rf /var/lib/apt/lists/*
RUN test -n "$XPACK_SHA256" && curl -fsSL "$XPACK_URL" -o /tmp/x.tgz && echo "$XPACK_SHA256  /tmp/x.tgz" | sha256sum -c - && mkdir -p /opt/xpack && tar -xzf /tmp/x.tgz -C /opt/xpack --strip-components=1 && rm /tmp/x.tgz
ENV XPACK_DIR=/opt/xpack
