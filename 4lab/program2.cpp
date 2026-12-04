#include <dlfcn.h>
#include "contracts.h"
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <string>
using namespace std;

PrimeCountFunction* prime = nullptr;
ConvertFunction* convert_number = nullptr;

bool write_all(int fd, const string& text)
{
    size_t offset = 0;
    while(offset < text.size())
    {
        ssize_t sent = write(fd, text.data() + offset, text.size() - offset);
        if(sent == -1 && errno == EINTR) continue;
        if(sent <= 0) return false;
        offset += static_cast<size_t>(sent);
    }
    return true;
}

void print_error(const string& text)
{
    write_all(STDERR_FILENO, text + "\n");
}

string number_text(int number)
{
    string text;
    do
    {
        text = static_cast<char>('0' + number % 10) + text;
        number /= 10;
    } while(number > 0);
    return text;
}

int read_number(int& number)
{
    string token;
    while(true)
    {
        char c;
        ssize_t received = read(STDIN_FILENO, &c, 1);
        if(received == -1 && errno == EINTR) continue;
        if(received == -1) return -1;
        if(received == 0)
        {
            if(token.empty()) return 0;
            break;
        }
        if(c == ' ' || c == '\n' || c == '\t' || c == '\r')
        {
            if(!token.empty()) break;
        }
        else token += c;
    }

    char* end;
    errno = 0;
    long value = strtol(token.c_str(), &end, 10);
    if(*end != '\0' || errno == ERANGE || value < INT_MIN || value > INT_MAX)
        return -1;
    number = static_cast<int>(value);
    return 1;
}

void* open_library()
{
    const char* path = "./libimpl1.so";

    void* library = dlopen(path, RTLD_NOW);
    if(library == nullptr)
    {
        print_error("Cannot open library");
        return nullptr;
    }

    prime = reinterpret_cast<PrimeCountFunction*>(dlsym(library, "prime_count"));
    convert_number = reinterpret_cast<ConvertFunction*>(dlsym(library, "convert"));
    if(prime == nullptr || convert_number == nullptr)
    {
        print_error("Cannot find functions");
        dlclose(library);
        return nullptr;
    }
    return library;
}

int main()
{
    void* library = open_library();
    if(library == nullptr) return 1;

    bool success = write_all(STDOUT_FILENO, "Library: 1\n");
    while(success)
    {
        int command;
        int state = read_number(command);
        if(state == 0) break;
        if(state == -1)
        {
            print_error("read failed");
            success = false;
            break;
        }

        if(command == 1)
        {
            int a, b;
            if(read_number(a) != 1 || read_number(b) != 1)
            {
                print_error("Enter two integers after 1");
                success = false;
                break;
            }
            int result = prime(a, b);
            if(result == -1)
            {
                print_error("Expected 1 <= a <= b");
                success = false;
                break;
            }
            success = write_all(STDOUT_FILENO, "Primes: " + number_text(result) + "\n");
        }
        else if(command == 2)
        {
            int x;
            if(read_number(x) != 1)
            {
                print_error("Enter an integer after 2");
                success = false;
                break;
            }
            char* result = convert_number(x);
            success = write_all(STDOUT_FILENO, string("Converted: ") + result + "\n");
        }
        else
        {
            print_error("Commands: 1 a b OR 2 x");
            success = false;
        }
    }

    if(dlclose(library) != 0)
    {
        print_error("Cannot close library");
        return 1;
    }
    if(!success) return 1;
    return 0;
}
