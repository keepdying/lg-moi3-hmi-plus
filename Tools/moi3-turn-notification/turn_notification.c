/* Loaded only by simplenav.service. Both supported receivers dispatch one
 * read per Simple_Socket record; neither phone app nor NavSD is modified. */
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#ifndef ROOT
#define ROOT ""
#endif
#define SETTINGS ROOT "/vw/moi3-hmi-trial"
#define ENABLED SETTINGS "/turn-notification.enabled"
#define READY ROOT "/run/hmiplus-turn-notification/ready"
#define SIMPLE_SOCKET ROOT "/tmp/Simple_Socket"

enum { RECORD_SIZE = 1000, TURN = 100, MANEUVER = 101, AA = 0, CARPLAY = 1 };
static int available;

/* systemd owns the lifetime of the runtime directory. If the service user
 * cannot see preferences or report readiness, keep factory behavior. */
__attribute__((constructor)) static void ready(void)
{
    if (access(SETTINGS, X_OK) != 0) return;
    int fd = open(READY, O_CREAT | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (fd < 0) return;
    close(fd);
    available = 1;
}

static int from_phone(int fd)
{
    struct sockaddr_un address;
    socklen_t length = sizeof(address);
    return getsockname(fd, (struct sockaddr *)&address, &length) == 0 &&
           address.sun_family == AF_UNIX &&
           length >= offsetof(struct sockaddr_un, sun_path) + sizeof(SIMPLE_SOCKET) &&
           !memcmp(address.sun_path, SIMPLE_SOCKET, sizeof(SIMPLE_SOCKET));
}

static void filter(int fd, unsigned char *data, size_t length)
{
    uint32_t event, technology;
    if (length < 9) return;
    memcpy(&event, data, 4);
    memcpy(&technology, data + 4, 4);
    if ((event != TURN && event != MANEUVER) || (technology != AA && technology != CARPLAY)) return;

    /* Leave route checks (102) and CarPlay's route-ended state intact so
     * SimpleNav can retire an existing route, including after a toggle. */
    if (technology == CARPLAY && event == TURN) {
        uint32_t state;
        if (length < 16) return;
        memcpy(&state, data + 12, 4);
        if (state == 0) return;
    }
    if (!from_phone(fd) || access(ENABLED, F_OK) == 0 || errno != ENOENT) return;

    /* Receive_Parsing ignores unknown events. Preserve the technology word
     * for the socket watchdog, and never return a fake EOF or short read. */
    memset(data, 0xff, sizeof(event));
}

/* glibc's unwrapped alias preserves read cancellation and error semantics. */
extern ssize_t __read(int, void *, size_t);
ssize_t read(int fd, void *buffer, size_t count)
{
    ssize_t size = __read(fd, buffer, count);
    if (available && count == RECORD_SIZE && size > 0) {
        int saved = errno;
        filter(fd, buffer, (size_t)size);
        errno = saved;
    }
    return size;
}
