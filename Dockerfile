FROM ubuntu:24.04

ENV TZ=Europe/Moscow
RUN ln -snf /usr/share/zoneinfo/$TZ /etc/localtime && echo $TZ > /etc/timezone

RUN apt update
RUN apt install -y gnupg
RUN apt update && apt -y upgrade

RUN apt install -y \
    build-essential \
    cmake \
    ccache \
    ninja-build \
    g++ \
    clang-19 \
    clang-format-19 \
    clang-tidy-19 \
    libclang-19-dev

RUN apt install -y \
    python3 \
    python3-pip \
    python3-venv \
    git

RUN DEBIAN_FRONTEND=noninteractive apt install -y \
    libpoco-dev \
    libjsoncpp-dev \
    libboost-dev \
    libre2-dev \
    libpng-dev \
    libjpeg-dev \
    libfftw3-dev \
    libedit-dev \
    libtbb-dev \
    protobuf-compiler \
    libprotoc-dev \
    libgflags-dev \
    libgoogle-glog-dev \
    m4 \
    firejail

RUN apt clean && rm -rf /var/lib/apt/lists/*
