FROM public.ecr.aws/ubuntu/ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build python3 python3-pip python3-setuptools \
    git ca-certificates file xxd libncurses5 libtinfo5 zlib1g bash \
 && ln -sf /bin/bash /bin/sh && ln -sf /usr/bin/python3 /usr/bin/python \
 && rm -rf /var/lib/apt/lists/*
RUN pip3 install --no-cache-dir kconfiglib==14.1.0 pycparser==2.21
WORKDIR /sdk/src
