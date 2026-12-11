FROM rockylinux:8

# 開発ツール・コンパイラ・Sanitizerランタイムのインストール
# Rocky Linux 8 の標準 GCC は GCC 8 系 (C++14 対応)
RUN dnf install -y --setopt=install_weak_deps=False \
        gcc-c++ \
        make \
        cmake \
        git \
        gdb \
        libasan \
        libubsan \
        which \
    && dnf clean all

# GoogleTest / GoogleMock v1.14.0 (C++14 対応の最終安定版) をソースからビルド・インストール
ARG GTEST_VERSION=v1.14.0
RUN git clone --depth 1 --branch ${GTEST_VERSION} https://github.com/google/googletest.git /tmp/googletest \
    && cmake -S /tmp/googletest -B /tmp/googletest/build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_CXX_STANDARD=14 \
        -DCMAKE_INSTALL_PREFIX=/usr/local \
        -DBUILD_GMOCK=ON \
        -DINSTALL_GTEST=ON \
    && cmake --build /tmp/googletest/build -j"$(nproc)" \
    && cmake --install /tmp/googletest/build \
    && rm -rf /tmp/googletest \
    && printf "/usr/local/lib\n/usr/local/lib64\n" > /etc/ld.so.conf.d/usr-local.conf \
    && ldconfig

WORKDIR /workspace
