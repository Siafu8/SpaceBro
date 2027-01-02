// Как груз лежит в конце установщика: блоки, потом список блоков и файлов, в самом конце Trailer.
#pragma once
static const char MAGIC[9] = "SIAFUSET";
static const unsigned BLOCK = 32u << 20;
struct Block { unsigned long long at, sum; unsigned packed, plain; };
struct Trailer { char magic[8]; unsigned long long stub, index, indexSize, indexSum, total; unsigned version, files; unsigned long long spare; };
static_assert(sizeof(Trailer) == 64 && sizeof(Block) == 24);
