#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <semaphore.h>
#include <errno.h>
#include <string>
using namespace std;

struct Message
{
    int length;
    int last;
    int finish;
    char text[4000];
};

bool write_all(int fd, const string& text)
{
    size_t offset = 0;
    while (offset < text.size())
    {
        ssize_t sent = write(fd, text.data() + offset, text.size() - offset);
        if (sent == -1 && errno == EINTR) continue;
        if (sent <= 0) return false;
        offset += static_cast<size_t>(sent);
    }
    return true;
}

void print_error(const string& text)
{
    write_all(STDERR_FILENO, text + "\n");
}

bool wait_ready(sem_t* ready)
{
    while (sem_wait(ready) == -1)
    {
        if (errno == EINTR) continue;
        return false;
    }
    return true;
}

bool write_reversed(const string& line)
{
    string result;
    size_t end = line.size();
    while (end > 0)
    {
        size_t start = end - 1;
        while (start > 0)
        {
            unsigned char byte = static_cast<unsigned char>(line[start]);
            if (byte < 128 || byte >= 192) break;
            start--;
        }
        for (size_t i = start; i < end; i++) result += line[i];
        end = start;
    }
    result += '\n';
    return write_all(STDOUT_FILENO, result);
}

int main(int argc, char* argv[])
{
    if (argc != 4)
    {
        print_error("Expected shared memory, ready and empty names");
        return 1;
    }
    int fd = shm_open(argv[1], O_RDWR, 0);
    if (fd == -1)
    {
        print_error("Child: shm_open failed");
        return 1;
    }
    void* memory = mmap(nullptr, sizeof(Message), PROT_READ | PROT_WRITE,
                        MAP_SHARED, fd, 0);
    if (memory == MAP_FAILED)
    {
        print_error("Child: mmap failed");
        close(fd);
        return 1;
    }
    Message* message = static_cast<Message*>(memory);
    sem_t* ready = sem_open(argv[2], 0);
    sem_t* empty = SEM_FAILED;
    bool success = ready != SEM_FAILED;
    if (success)
    {
        empty = sem_open(argv[3], 0);
        success = empty != SEM_FAILED;
    }
    if (!success) print_error("Child: sem_open failed");
    string line;
    while (success)
    {
        if (!wait_ready(ready))
        {
            print_error("Child: sem_wait failed");
            success = false;
            break;
        }
        int length = message->length;
        bool last = message->last;
        bool finish = message->finish;
        if (length < 0 || length > static_cast<int>(sizeof(message->text)))
        {
            print_error("Child: invalid message length");
            success = false;
            break;
        }
        for (int i = 0; i < length; i++) line += message->text[i];
        if (sem_post(empty) == -1)
        {
            print_error("Child: sem_post failed");
            success = false;
            break;
        }
        if (finish) break;
        if (last)
        {
            if (!write_reversed(line))
            {
                print_error("Child: output failed");
                success = false;
            }
            line.clear();
        }
    }
    if (ready != SEM_FAILED && sem_close(ready) == -1) success = false;
    if (empty != SEM_FAILED && sem_close(empty) == -1) success = false;
    if (munmap(memory, sizeof(Message)) == -1) success = false;
    if (close(fd) == -1) success = false;
    if (close(STDOUT_FILENO) == -1) success = false;
    if (!success) print_error("Child finished with an error");
    return success ? 0 : 1;
}
