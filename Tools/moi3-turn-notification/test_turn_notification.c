/* Exercise the actual service read boundary, including descriptor reuse. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#ifndef ROOT
#define ROOT ""
#endif
#define ENABLED ROOT "/vw/moi3-hmi-trial/turn-notification.enabled"
#define READY ROOT "/run/hmiplus-turn-notification/ready"

static int client, server;
static void connect_pair(const char *path)
{
    struct sockaddr_un addr = { .sun_family = AF_UNIX };
    assert(strlen(path) < sizeof(addr.sun_path));
    strcpy(addr.sun_path, path);
    int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    assert(bind(listener, (void *)&addr, sizeof(addr)) == 0);
    assert(listen(listener, 1) == 0);
    client = socket(AF_UNIX, SOCK_STREAM, 0);
    assert(connect(client, (void *)&addr, sizeof(addr)) == 0);
    server = accept(listener, NULL, NULL);
    assert(server >= 0);
    close(listener);
    assert(unlink(path) == 0);
}

static void check(uint32_t event, uint32_t tech, uint32_t state, size_t bytes, int suppressed)
{
    uint32_t packet[250] = {event, tech, 1, state, 300};
    uint32_t received[250];
    assert(write(client, packet, bytes) == (ssize_t)bytes);
    errno = EBUSY;
    assert(read(server, received, sizeof(received)) == (ssize_t)bytes);
    assert(errno == EBUSY);
    if (suppressed) assert(received[0] != 100 && received[0] != 101 && received[0] != 102);
    else assert(received[0] == event);
    assert(!memcmp(packet + 1, received + 1, bytes - 4));
}

int main(int argc, char **argv)
{
    connect_pair(ROOT "/tmp/Simple_Socket");
    if (argc == 2 && !strcmp(argv[1], "unavailable")) {
        assert(access(READY, F_OK) != 0);
        check(100, 0, 1, 1000, 0);
        check(101, 1, 1, 1000, 0);
        return 0;
    }
    assert(access(READY, F_OK) == 0);
    for (unsigned tech = 0; tech <= 1; ++tech) {
        check(100, tech, 1, 1000, 1);
        check(101, tech, 1, 1000, 1);
        check(102, tech, 1, 1000, 0);
        check(101, tech, 1, 8, 0);
        check(103, tech, 1, 1000, 0);
        int fd = open(ENABLED, O_WRONLY | O_CREAT | O_EXCL, 0600);
        assert(fd >= 0);
        close(fd);
        check(100, tech, 1, 1000, 0);
        check(101, tech, 1, 1000, 0);
        assert(unlink(ENABLED) == 0);
        check(100, tech, 1, 1000, 1);
    }
    check(100, 1, 0, 1000, 0);
    check(100, 1, 1, 12, 0);
    check(100, 2, 1, 1000, 0);
    close(client);
    char buf[1000];
    assert(read(server, buf, sizeof(buf)) == 0);
    close(server);
    connect_pair(ROOT "/tmp/Simple_Socket.other");
    check(100, 1, 1, 1000, 0);
    check(101, 0, 1, 1000, 0);
    puts("Turn notification: AA, CarPlay, live preference, teardown and unrelated traffic passed");
    return 0;
}
