# OpenROAD Build & Install Guide — Ubuntu 24.04 LTS

Bu döküman, OpenROAD'ı 3D Viewer Enhancement dahil olacak şekilde Ubuntu 24.04 (Noble) üzerinde sıfırdan derlemek için gereken tüm adımları içerir.

## Sistem Gereksinimleri

- **OS:** Ubuntu 24.04 LTS (Noble Numbat)
- **CPU:** Minimum 4 çekirdek (20 çekirdek önerilir)
- **RAM:** Minimum 8 GB (16+ GB önerilir)
- **Disk:** Minimum 20 GB boş alan
- **GPU:** OpenGL 4.0+ destekli (3D Viewer için)

## 1. Sistem Paketleri

```bash
sudo apt update && sudo apt upgrade -y

# Temel build araçları
sudo apt install -y \
    build-essential \
    gcc \
    g++ \
    clang \
    git \
    wget \
    curl \
    pkg-config \
    autoconf \
    automake \
    libtool

# CMake (3.31+)
# Ubuntu 24.04 varsayılan cmake eski olabilir, güncel sürüm gerekebilir:
wget https://github.com/Kitware/CMake/releases/download/v3.31.9/cmake-3.31.9-linux-x86_64.sh
chmod +x cmake-3.31.9-linux-x86_64.sh
sudo ./cmake-3.31.9-linux-x86_64.sh --prefix=/usr/local --skip-license

# Bison & Flex
sudo apt install -y bison flex

# TCL (8.6)
sudo apt install -y tcl tcl-dev tcl8.6 tcl8.6-dev tcl-tclreadline

# Qt5 (GUI için)
sudo apt install -y \
    qtbase5-dev \
    qtbase5-dev-tools \
    libqt5charts5-dev \
    libqt5opengl5-dev \
    libqt5svg5-dev

# OpenGL / Mesa (3D Viewer için)
sudo apt install -y \
    mesa-utils \
    libgl-dev \
    libglu1-mesa-dev \
    libegl-dev \
    libgl1-mesa-dri

# Zlib
sudo apt install -y zlib1g-dev

# Python 3
sudo apt install -y python3 python3-dev python3-pip

# Diğer araçlar
sudo apt install -y \
    libreadline-dev \
    libffi-dev \
    libgomp1 \
    ninja-build \
    jq
```

## 2. Source'dan Derlenen Bağımlılıklar

OpenROAD'ın belirli sürümlere ihtiyacı vardır; bunlar source'dan derlenir.

### 2.1 SWIG 4.3.0

```bash
cd /tmp
wget https://github.com/swig/swig/archive/refs/tags/v4.3.0.tar.gz
tar xzf v4.3.0.tar.gz
cd swig-4.3.0
sudo apt install -y libpcre2-dev
./autogen.sh
./configure --prefix=/usr/local
make -j$(nproc)
sudo make install
```

### 2.2 Boost 1.89.0

```bash
cd /tmp
wget https://archives.boost.io/release/1.89.0/source/boost_1_89_0.tar.gz
tar xzf boost_1_89_0.tar.gz
cd boost_1_89_0
./bootstrap.sh --prefix=/usr/local
sudo ./b2 install -j$(nproc) \
    --with-serialization \
    --with-system \
    --with-filesystem \
    --with-thread \
    --with-chrono \
    --with-iostreams \
    --with-test \
    --with-program_options
```

### 2.3 Eigen 3.4

```bash
cd /tmp
git clone --branch 3.4 --depth 1 https://gitlab.com/libeigen/eigen.git
cd eigen
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
sudo make install
```

### 2.4 spdlog 1.15.0

```bash
cd /tmp
git clone --branch v1.15.0 --depth 1 https://github.com/gabime/spdlog.git
cd spdlog
mkdir build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local -DSPDLOG_BUILD_SHARED=ON
make -j$(nproc)
sudo make install
```

### 2.5 OR-Tools 9.14

```bash
cd /tmp
wget https://github.com/google/or-tools/releases/download/v9.14/or-tools_amd64_ubuntu-24.04_cpp_v9.14.6206.tar.gz
sudo mkdir -p /opt/or-tools
sudo tar xzf or-tools_amd64_ubuntu-24.04_cpp_v9.14.6206.tar.gz -C /opt/or-tools --strip-components=1
```

## 3. OpenROAD'ı Clone & Build

```bash
cd ~/github   # veya istediğiniz dizin
git clone --recursive https://github.com/muratkarahan/OpenROAD-3DViewer-Enhancement.git OpenROAD
cd OpenROAD

# Build dizini oluştur
mkdir -p build && cd build

# CMake configure
cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr/local \
    -DGPU=ON \
    -DGUI=ON \
    -DOR_TOOLS_PATH=/opt/or-tools

# Derleme (tüm çekirdekleri kullan)
make -j$(nproc)
```

## 4. Ortam Değişkenleri

```bash
# ~/.bashrc dosyasına ekleyin:
export LD_LIBRARY_PATH=/opt/or-tools/lib:$LD_LIBRARY_PATH
export QT_QPA_PLATFORM=xcb
export PATH=~/github/OpenROAD/build/bin:$PATH
```

```bash
source ~/.bashrc
```

## 5. Test Çalıştırma

### 5.1 Versiyon Kontrolü

```bash
openroad -version
# Beklenen çıktı: OpenROAD 26Q1-xxxx +GPU +GUI +Python
```

### 5.2 GCD Tasarımı ile 3D Viewer Testi

Nangate45 platform dosyaları için OpenROAD-flow-scripts gereklidir:

```bash
cd ~/github
git clone --recursive https://github.com/The-OpenROAD-Project/OpenROAD-flow-scripts.git
```

Örnek TCL script ile başlatın:

```bash
openroad -gui examples/3d_viewer/open_gcd_gui.tcl
```

### 5.3 TCL Konsolunda 3D Komutları

OpenROAD GUI açıldıktan sonra TCL konsoluna:

```tcl
# 3D Viewer'ı aç
gui::show_widget "3D Viewer"

# Kamera kontrolleri
gui::set_3d_view "iso"       ;# İzometrik
gui::set_3d_view "top"       ;# Üstten
gui::set_3d_view "front"     ;# Önden
gui::set_3d_view "side"      ;# Yandan

# Yakınlaştırma
gui::set_3d_zoom 30.0        ;# Yakın (stack detayı)
gui::set_3d_zoom 80.0        ;# Orta mesafe
gui::set_3d_zoom 150.0       ;# Uzak
```

## 6. Klavye Kısayolları (3D Viewer)

| Tuş | İşlev |
|-----|-------|
| `R` | İzometrik görünüme sıfırla |
| `T` | Üstten görünüm |
| `F` | Önden görünüm |
| `+` | Yakınlaştır |
| `-` | Uzaklaştır |

## 7. Sorun Giderme

### OpenGL hatası alıyorsanız
```bash
glxinfo | grep "OpenGL version"
# Minimum: OpenGL 4.0
# Mesa veya NVIDIA driver güncel olmalı
```

### Qt plugin hatası
```bash
export QT_QPA_PLATFORM=xcb
# veya X11 forwarding ile:
export DISPLAY=:0
```

### OR-Tools bulunamıyor
```bash
export LD_LIBRARY_PATH=/opt/or-tools/lib:$LD_LIBRARY_PATH
# Boost cmake uyumsuzluğu varsa:
sudo cp -r /usr/local/lib/cmake/boost_iostreams-1.89.0 \
           /opt/or-tools/lib/cmake/boost_iostreams-1.87.0
```

## Kullanılan Sürümler (Bu Ortam)

| Bileşen | Sürüm |
|---------|-------|
| Ubuntu | 24.04 LTS (Noble) |
| GCC | 13.3.0 |
| CMake | 3.31.9 |
| Python | 3.13.11 |
| Qt | 5.15.13 |
| SWIG | 4.3.0 |
| Boost | 1.89.0 |
| Eigen | 3.4 |
| OR-Tools | 9.14.6206 |
| Clang | 18.1.3 |
| Bison | 3.8.2 |
| Flex | 2.6.4 |
| OpenGL | 4.6 (Mesa Intel) |
| TCL | 8.6.14 |
