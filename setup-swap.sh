#!/bin/bash

# IMPORTANT: DOES NOT PERSIST SWAP-SPACE (DOES NOT INTEND TO)

SWAP_SPACE_FILE="/swapfile"

# Basically infinite for ~100MB sort-data
SWAP_SPACE_SIZE=1G

sudo fallocate -l $SWAP_SPACE_SIZE $SWAP_SPACE_FILE

sudo chmod 600 $SWAP_SPACE_FILE

sudo mkswap $SWAP_SPACE_FILE

sudo swapon $SWAP_SPACE_FILE

# IMPORTANT:
# - Can be disabled via "sudo swapoff -v /swapfile"
# - Can be re-enabled via "sudo swapon /swapfile"
