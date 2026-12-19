/* fork + exec from the client. Reads records from the pipe on stdin and appends them to the replay file.
 * Usage: replay_recorder <file>. Exits when the pipe is closed. */
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    int fd = open(argv[1], O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) { perror("replay_recorder"); return 1; }
    char buf[4096];
    ssize_t n;
    while ((n = read(0, buf, sizeof buf)) > 0)
        if (write(fd, buf, n) < 0) break;
    close(fd);
    return 0;
}
