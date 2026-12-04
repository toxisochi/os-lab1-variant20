#ifndef CONTRACTS_H
#define CONTRACTS_H

extern "C" int prime_count(int a, int b);
extern "C" char* convert(int x);

typedef int PrimeCountFunction(int, int);
typedef char* ConvertFunction(int);

#endif
