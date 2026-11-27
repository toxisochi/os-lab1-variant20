#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <semaphore.h>
#include <signal.h>
#include <errno.h>
#include <string>
using namespace std;

struct Message
{
    int length;
    int last; // 1 0
    int finish; // 1 0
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

string pid_text(pid_t pid)
{
    string result;
    do
    {
        result = static_cast<char>('0' + pid % 10) + result;
        pid /= 10;
    } while (pid > 0);
    return result;
}

int read_line(string& line)
{
    line.clear();
    while (true)
    {
        char symbol;
        ssize_t count = read(STDIN_FILENO, &symbol, 1);
        if (count == -1 && errno == EINTR) continue;
        if (count == -1) return -1;
        if (count == 0) return line.empty() ? 0 : 1;
        if (symbol == '\n') return 1;
        line += symbol;
    }
}

bool wait_empty(sem_t* empty)
{
    while (sem_wait(empty) == -1)
    {
        if (errno == EINTR) continue;
        return false;
    }
    return true;
}

bool send_line(Message* message, sem_t* empty, sem_t* ready,
               const string& line, bool finish)
{
    size_t offset = 0;
    do
    {
        if (!wait_empty(empty)) return false;
        size_t count = line.size() - offset;
        if (count > sizeof(message->text)) count = sizeof(message->text);
        for (size_t i = 0; i < count; i++)
            message->text[i] = line[offset + i];
        offset += count;
        message->length = static_cast<int>(count);
        message->last = offset == line.size();
        message->finish = finish;
        if (sem_post(ready) == -1) return false;
    } while (offset < line.size());
    return true;
}

bool wait_child(pid_t pid)
{
    if (pid <= 0) return true;
    int status = 0;
    pid_t result;
    do
    {
        result = waitpid(pid, &status, 0);
    } while (result == -1 && errno == EINTR);
    if (result == -1) return false;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main()
{
    string filename1, filename2;
    if (read_line(filename1) != 1 || read_line(filename2) != 1)
    {
        print_error("Enter two output filenames");
        return 1;
    }
    if (filename1.empty() || filename2.empty() || filename1 == filename2)
    {
        print_error("Enter two different new output filenames");
        return 1;
    }

    if (access("./child1", X_OK) == -1 || access("./child2", X_OK) == -1)
    {
        print_error("Build child1 and child2 before running parent");
        return 1;
    }

    int file_fd1 = open(filename1.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (file_fd1 == -1)
    {
        print_error("Cannot create first output file");
        return 1;
    }
    int file_fd2 = open(filename2.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (file_fd2 == -1)
    {
        print_error("Cannot create second output file");
        close(file_fd1);
        return 1;
    }

    string base = "/os_lab3_" + pid_text(getpid());
    string name1 = base + "_1";
    string name2 = base + "_2";
    string ready_name1 = name1 + "_ready";
    string ready_name2 = name2 + "_ready";
    string empty_name1 = name1 + "_empty";
    string empty_name2 = name2 + "_empty";

    int fd1 = -1;
    int fd2 = -1;
    Message* message1 = nullptr;
    Message* message2 = nullptr;
    sem_t* ready1 = SEM_FAILED;
    sem_t* ready2 = SEM_FAILED;
    sem_t* empty1 = SEM_FAILED;
    sem_t* empty2 = SEM_FAILED;
    pid_t pid1 = -1;
    pid_t pid2 = -1;
    bool success = true;

    if (success)
    {
        fd1 = shm_open(name1.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd1 == -1) success = false;
    }
    if (success && ftruncate(fd1, sizeof(Message)) == -1) success = false;
    if (success)
    {
        void* memory = mmap(nullptr, sizeof(Message), PROT_READ | PROT_WRITE,
                            MAP_SHARED, fd1, 0);
        if (memory == MAP_FAILED) success = false;
        else message1 = static_cast<Message*>(memory);
    }
    if (success)
    {
        ready1 = sem_open(ready_name1.c_str(), O_CREAT | O_EXCL, 0600, 0);
        if (ready1 == SEM_FAILED) success = false;
    }
    if (success)
    {
        empty1 = sem_open(empty_name1.c_str(), O_CREAT | O_EXCL, 0600, 1);
        if (empty1 == SEM_FAILED) success = false;
    }

    if (success)
    {
        fd2 = shm_open(name2.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
        if (fd2 == -1) success = false;
    }
    if (success && ftruncate(fd2, sizeof(Message)) == -1) success = false;
    if (success)
    {
        void* memory = mmap(nullptr, sizeof(Message), PROT_READ | PROT_WRITE,
                            MAP_SHARED, fd2, 0);
        if (memory == MAP_FAILED) success = false;
        else message2 = static_cast<Message*>(memory);
    }
    if (success)
    {
        ready2 = sem_open(ready_name2.c_str(), O_CREAT | O_EXCL, 0600, 0);
        if (ready2 == SEM_FAILED) success = false;
    }
    if (success)
    {
        empty2 = sem_open(empty_name2.c_str(), O_CREAT | O_EXCL, 0600, 1);
        if (empty2 == SEM_FAILED) success = false;
    }

    if (!success) print_error("Cannot create shared memory or semaphores");

    if (success)
    {
        pid1 = fork();
        if (pid1 == -1)
        {
            print_error("fork failed");
            success = false;
        }
        else if (pid1 == 0)
        {
            if (dup2(file_fd1, STDOUT_FILENO) == -1)
            {
                print_error("dup2 failed");
                _exit(1);
            }
            close(file_fd1);
            close(file_fd2);
            execl("./child1", "child1", name1.c_str(),
                  ready_name1.c_str(), empty_name1.c_str(),
                  static_cast<char*>(nullptr));
            print_error("Cannot execute child1");
            _exit(1);
        }
    }

    if (success)
    {
        pid2 = fork();
        if (pid2 == -1)
        {
            print_error("fork failed");
            success = false;
        }
        else if (pid2 == 0)
        {
            if (dup2(file_fd2, STDOUT_FILENO) == -1)
            {
                print_error("dup2 failed");
                _exit(1);
            }
            close(file_fd1);
            close(file_fd2);
            execl("./child2", "child2", name2.c_str(),
                  ready_name2.c_str(), empty_name2.c_str(),
                  static_cast<char*>(nullptr));
            print_error("Cannot execute child2");
            _exit(1);
        }
    }

    if (close(file_fd1) == -1) success = false;
    if (close(file_fd2) == -1) success = false;

    string line;
    while (success)
    {
        int state = read_line(line);
        if (state == 0) break;
        if (state == -1)
        {
            print_error("Input failed");
            success = false;
            break;
        }
        size_t length = 0;
        for (size_t i = 0; i < line.size(); i++)
        {
            unsigned char byte = static_cast<unsigned char>(line[i]);
            if (byte < 128 || byte >= 192) length++;
        }
        if (length <= 10)
            success = send_line(message1, empty1, ready1, line, false);
        else
            success = send_line(message2, empty2, ready2, line, false);
        if (!success) print_error("Cannot send line");
    }
    if (success) success = send_line(message1, empty1, ready1, "", true);
    if (success) success = send_line(message2, empty2, ready2, "", true);

    if (!success)
    {
        if (pid1 > 0 && kill(pid1, SIGTERM) == -1 && errno != ESRCH)
            print_error("Cannot stop first child");
        if (pid2 > 0 && kill(pid2, SIGTERM) == -1 && errno != ESRCH)
            print_error("Cannot stop second child");
    }
    if (!wait_child(pid1))
    {
        print_error("First child finished with an error");
        success = false;
    }
    if (!wait_child(pid2))
    {
        print_error("Second child finished with an error");
        success = false;
    }

    bool released = true;
    if (ready1 != SEM_FAILED)
    {
        if (sem_close(ready1) == -1) released = false;
        if (sem_unlink(ready_name1.c_str()) == -1) released = false;
    }
    if (empty1 != SEM_FAILED)
    {
        if (sem_close(empty1) == -1) released = false;
        if (sem_unlink(empty_name1.c_str()) == -1) released = false;
    }
    if (message1 != nullptr && munmap(message1, sizeof(Message)) == -1)
        released = false;
    if (fd1 != -1)
    {
        if (close(fd1) == -1) released = false;
        if (shm_unlink(name1.c_str()) == -1) released = false;
    }
    if (ready2 != SEM_FAILED)
    {
        if (sem_close(ready2) == -1) released = false;
        if (sem_unlink(ready_name2.c_str()) == -1) released = false;
    }
    if (empty2 != SEM_FAILED)
    {
        if (sem_close(empty2) == -1) released = false;
        if (sem_unlink(empty_name2.c_str()) == -1) released = false;
    }
    if (message2 != nullptr && munmap(message2, sizeof(Message)) == -1)
        released = false;
    if (fd2 != -1)
    {
        if (close(fd2) == -1) released = false;
        if (shm_unlink(name2.c_str()) == -1) released = false;
    }
    if (!released)
    {
        print_error("Cannot release all resources");
        success = false;
    }
    return success ? 0 : 1;
}
