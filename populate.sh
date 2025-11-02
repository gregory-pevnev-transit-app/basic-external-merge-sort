#!/bin/bash

mkdir -p ./build
g++ -std=c++20 -Wall ./src/data/populate.cpp -o ./build/populate

./build/populate ./workspace/data 33000000
