#include <string>
#include <vector>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/wait.h>
using namespace std;

struct Job
{
    string name;
    string command;
    string deps;
    vector<int> dependents;
    vector<int> neighbours;
    int deps_count = 0;
};

void print(const string& text)
{
    size_t sent = 0;
    while(sent < text.size())
    {
        ssize_t n = write(1, text.data() + sent, text.size() - sent);
        if(n == -1 && errno == EINTR) continue;
        if(n <= 0) return;
        sent += n;
    }
}

int read_line(int fd, string& line)
{
    line.clear();
    char c;
    while(true)
    {
        ssize_t n = read(fd, &c, 1);
        if(n == -1) return -1;
        if(n == 0) return !line.empty();
        if(c == '\n') return 1;
        line += c;
    }
}

int find_job(const vector<Job>& jobs, const string& name) // найти индекс джоба
{
    for(int i = 0; i < (int)jobs.size(); i++)
        if(jobs[i].name == name) return i;
    return -1;
}

bool read_jobs(int fd, vector<Job>& jobs) // прочитать ini
{
    string line;
    int state;
    while((state = read_line(fd, line)) == 1)
    {
        if(line.empty() || line[0] == '#' || line[0] == ';') continue;

        if(line[0] == '[' && line.back() == ']') // команда job
        {
            Job job;
            job.name = line.substr(1, line.size() - 2);
            if(job.name.empty() || find_job(jobs, job.name) != -1) return false;
            jobs.push_back(job);
            continue;
        }

        size_t pos = line.find('=');
        if(jobs.empty() || pos == string::npos) return false;
        string key = line.substr(0, pos);
        string value = line.substr(pos + 1);
        if(key == "command") jobs.back().command = value;
        if(key == "deps") jobs.back().deps = value;
    }
    return state == 0 && !jobs.empty();
}

bool build_graph(vector<Job>& jobs)
{
    for(int i = 0; i < (int)jobs.size(); i++)
    {
        if(jobs[i].command.empty()) return false;
        const string& deps = jobs[i].deps;
        if(deps.empty()) continue;

        size_t start = 0;
        while(true)
        {
            size_t end = deps.find(',', start);
            string name = deps.substr(start, end - start);
            int parent = find_job(jobs, name);
            if(parent == -1)
            {
                print("Unknown dependency: " + name + "\n");
                return false;
            }

            jobs[parent].dependents.push_back(i);
            jobs[i].deps_count++;
            jobs[parent].neighbours.push_back(i);
            jobs[i].neighbours.push_back(parent);
            if(end == string::npos) break;
            start = end + 1;
        }
    }
    return true;
}

bool connected(const vector<Job>& jobs) // связность графа  BFS
{
    vector<int> queue = {0};
    vector<char> seen(jobs.size(), 0);
    seen[0] = 1;

    for(size_t i = 0; i < queue.size(); i++)
    {
        int current = queue[i];
        for(int v : jobs[current].neighbours)
        {
            if(seen[v]) continue;
            seen[v] = 1;
            queue.push_back(v);
        }
    }
    return queue.size() == jobs.size();
}

bool make_order(const vector<Job>& jobs, vector<int>& order) // Алгоритм Кана
{
    vector<int> deps_left(jobs.size());
    for(int i = 0; i < (int)jobs.size(); i++)
    {
        deps_left[i] = jobs[i].deps_count;
        if(deps_left[i] == 0) order.push_back(i);
    }

    for(size_t i = 0; i < order.size(); i++)
    {
        int current = order[i];
        for(int v : jobs[current].dependents)
        {
            deps_left[v]--;
            if(deps_left[v] == 0) order.push_back(v);
        }
    }
    return order.size() == jobs.size();
}

bool run_job(const string& command)
{
    pid_t pid = fork();
    if(pid == -1) return false;
    if(pid == 0)
    {
        execl("/bin/sh", "sh", "-c", command.c_str(), (char*)nullptr);
        _exit(1);
    }

    int status;
    while(waitpid(pid, &status, 0) == -1)
        if(errno != EINTR) return false;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(int argc, char* argv[])
{
    if(argc != 2)
    {
        print("Usage: dag file.ini\n");
        return 2;
    }

    int fd = open(argv[1], O_RDONLY);
    if(fd == -1)
    {
        print("Cannot open config\n");
        return 2;
    }

    vector<Job> jobs;
    bool ok = read_jobs(fd, jobs);
    close(fd);
    if(!ok || !build_graph(jobs))
    {
        print("Invalid config\n");
        return 2;
    }
    if(!connected(jobs))
    {
        print("Disconnected graph\n");
        return 2;
    }

    vector<int> order;
    if(!make_order(jobs, order))
    {
        print("Cycle detected\n");
        return 2;
    }

    for(int i : order)
    {
        const Job& job = jobs[i];
        print("Start: " + job.name + "\n");
        if(!run_job(job.command))
        {
            print("Failed: " + job.name + "\n");
            return 1;
        }
        print("Done: " + job.name + "\n");
    }
    return 0;
}
