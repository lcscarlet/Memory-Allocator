# Memory-Allocator
A simple, bare-bones memory allocator in C++ 23, with more thread safety than usual. Not for production use. It implements basic malloc, free, calloc, and realloc functionality using a simple first-fit free list and page-backed memory obtained through mmap. The goal of the project is to demonstrate how dynamic memory allocation works beneath the standard library, while keeping the implementation small enough to fully understand in a single sitting.

### Build Instructions
```g++ -std=c++23 -Wall -Wextra -O2 -pthread main.cpp -o test_allocator```
