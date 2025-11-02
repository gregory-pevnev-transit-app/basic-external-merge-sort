#!/bin/bash

# 
# Setting up C-Groups (V2)
# 

ROOT_SUBTREE_CONTROL=/sys/fs/cgroup/cgroup.subtree_control

# Setting up all the controllers to be available for the C-Groups
echo "+cpu" | sudo tee $ROOT_SUBTREE_CONTROL
echo "+memory" | sudo tee $ROOT_SUBTREE_CONTROL
echo "+io" | sudo tee $ROOT_SUBTREE_CONTROL
