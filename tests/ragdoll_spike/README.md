# M7a standalone experiment

These executables are not linked into the game. Run from the repository root:

```sh
c++ -std=c++11 -O2 -Wall -Wextra -Werror tests/ragdoll_spike/spike.cpp -o /tmp/ragdoll-custom
for hz in 30 60 120; do for impact in 0 1; do /tmp/ragdoll-custom 1 "$hz" "$impact"; done; done
/tmp/ragdoll-custom 32 60 0
# Optional bounded 120 Hz scheduling with and without a 250 ms stall.
for hz in 30 60 120; do for stall in 0 1; do /tmp/ragdoll-custom 1 "$hz" 1 1 "$stall"; done; done
```

To reproduce the external-library comparison, fetch the exact Bullet commit
into a temporary directory (do not vendor it), build only its core archives and
link the same harness. Requires Git, CMake, a C++ compiler and network access:

```sh
git clone https://github.com/bulletphysics/bullet3.git /tmp/revc-bullet
git -C /tmp/revc-bullet checkout --detach 2c204c49e56ed15ec5fcfa71d199ab6d6570b3f5
cmake -S /tmp/revc-bullet -B /tmp/revc-bullet-build -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_BULLET3=OFF -DBUILD_BULLET2_DEMOS=OFF -DBUILD_CPU_DEMOS=OFF \
  -DBUILD_EXTRAS=OFF -DBUILD_UNIT_TESTS=OFF -DBUILD_PYBULLET=OFF \
  -DUSE_GRAPHICAL_BENCHMARK=OFF -DUSE_GLUT=OFF -DINSTALL_LIBS=OFF
cmake --build /tmp/revc-bullet-build --target BulletDynamics BulletCollision LinearMath --parallel 2
c++ -std=c++11 -O2 -Wall -Wextra -Werror -DSPIKE_BULLET -I/tmp/revc-bullet/src \
  tests/ragdoll_spike/spike.cpp /tmp/revc-bullet-build/src/BulletDynamics/libBulletDynamics.a \
  /tmp/revc-bullet-build/src/BulletCollision/libBulletCollision.a \
  /tmp/revc-bullet-build/src/LinearMath/libLinearMath.a -o /tmp/ragdoll-bullet
for hz in 30 60 120; do for impact in 0 1; do /tmp/ragdoll-bullet 1 "$hz" "$impact" || echo 'sanity threshold failed'; done; done
for hz in 30 60 120; do for stall in 0 1; do /tmp/ragdoll-bullet 1 "$hz" 1 1 "$stall"; done; done
for n in 1 8 32; do for i in 1 2 3; do /tmp/ragdoll-custom "$n" 60 0; /tmp/ragdoll-bullet "$n" 60 0; done; done
size /tmp/ragdoll-custom /tmp/ragdoll-bullet
```

The measured 30 Hz Bullet impact exceeds the deliberately loose 0.25-unit
penetration sanity limit and exits nonzero. Timings vary by machine. See the
[report](../../docs/08-ragdoll-feasibility.md) for method and limitations.

A separate test-only CMake project and `ragdoll-spike.yml` workflow also build
the pinned Bullet source for desktop and cross-compile Android/Switch. Desktop
CI runs its CTest sanity checks; cross-compiled binaries are not device tests.
This project is never included in the game's build or distributed with it.
