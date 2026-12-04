#include "contracts.h"

extern "C" int prime_count(int a, int b)
{
    if(a < 1 || b < a)
    {
        return -1;
    }

    int count = 0;
    for(long long number = a; number <= b; number++)
    {
        bool prime = number >= 2;
        for(int divisor = 2; divisor < number; divisor++)
        {
            if(number % divisor == 0)
            {
                prime = false;
                break;
            }
        }
        if(prime) count++;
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
        text[length] = '0' + number % 2;
        length++;
        number /= 2;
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
