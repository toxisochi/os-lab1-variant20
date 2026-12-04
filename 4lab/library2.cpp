#include "contracts.h"
#include <vector>
using namespace std;

extern "C" int prime_count(int a, int b)
{
    if(a < 1 || b < a)
    {
        return -1;
    }

    vector<char> composite(static_cast<size_t>(b) + 1, 0);

    for(int i = 2; i < b; i++)
    {
        if(composite[i] == 0)
        {
            long long multiple = i;
            multiple += i;
            while(multiple <= b)
            {
                composite[multiple] = 1;
                multiple += i;
            }
        }
    }

    int count = 0;
    for(long long number = a; number <= b; number++)
    {
        if(number >= 2 && composite[number] == 0) count++;
    }
    return count;
}

extern "C" char* convert(int x)
{
    static char text[64];
    long long number = x;
    bool negative = number < 0;
    if(negative) number = -number;

    int length = 0;
    do
    {
        text[length] = '0' + number % 3;
        length++;
        number /= 3;
    } while(number > 0);

    if(negative) text[length++] = '-';
    for(int i = 0; i < length / 2; i++)
    {
        char temp = text[i];
        text[i] = text[length - i - 1];
        text[length - i - 1] = temp;
    }
    text[length] = '\0';
    return text;
}
