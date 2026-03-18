# C++ Mini Shell

This project implements a simple Unix-like command shell written in C++.

The shell supports foreground and background processes, signal handling,
process control, and basic job management.

## Features

- Execute Linux commands
- Background processes using &
- Stop processes
- Continue stopped processes
- Signal handling (SIGCHLD, SIGTSTP)

## Compile

g++ -std=c++17 myshell.cpp -o myshell

## Run

./myshell

Example:

$ ls
$ sleep 10 &
