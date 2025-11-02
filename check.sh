#!/bin/bash

mkdir -p ./build
g++ -std=c++20 -Wall ./src/data/check.cpp -o ./build/check

./build/check ./workspace/data 33000000
