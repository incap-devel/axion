#!/bin/bash

set -e

echo "Building Axion compiler..."

if [ ! -d "build" ]; then
    mkdir build
fi

cd build
cmake ..
make -j$(nproc)

echo ""
echo "Build complete! Binary: build/axion"

