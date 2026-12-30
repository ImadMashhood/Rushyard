#!/bin/bash
# Runs only inside the dedicated Rushyard WSL instance.
set -euo pipefail
test "$(rpm -E '%fedora')" = 44
dnf -y --setopt=install_weak_deps=False install \
  ca-certificates shadow-utils tar gzip findutils \
  mesa-vulkan-drivers vulkan-loader vulkan-tools libglvnd-glx libglvnd-egl \
  libXcursor libXinerama libXrandr libXi libXext libXScrnSaver libXfixes \
  libXrender libX11 libxkbcommon libxkbcommon-x11 alsa-lib pulseaudio-libs \
  libdecor fontconfig google-noto-sans-vf-fonts
if ! id player >/dev/null 2>&1; then useradd -m player; fi
test "$(id -u player)" != 0
touch /etc/rushyard-v1
