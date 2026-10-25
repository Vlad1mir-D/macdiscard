// macdiscard2: blkdiscard-like whole-device UNMAP/TRIM for macOS
// usage: sudo ./macdiscard2 [-c chunk_MiB] [-j threads] /dev/rdiskN
//   default: the whole device as ONE extent in ONE ioctl (like blkdiscard)
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/disk.h>

static int fd;
static uint64_t total, chunk;
static _Atomic uint64_t next_off, done_bytes;
static _Atomic int failed;

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void *worker(void *arg)
{
    (void)arg;
    while (!failed) {
        uint64_t off = atomic_fetch_add(&next_off, chunk);
        if (off >= total)
            break;
        dk_extent_t ext = { .offset = off,
                            .length = (total - off < chunk) ? total - off : chunk };
        dk_unmap_t um;
        memset(&um, 0, sizeof(um));
        um.extents = &ext;
        um.extentsCount = 1;
        if (ioctl(fd, DKIOCUNMAP, &um) < 0) {
            fprintf(stderr, "\nDKIOCUNMAP at offset %llu failed: %s\n",
                    (unsigned long long)off, strerror(errno));
            failed = 1;
            break;
        }
        atomic_fetch_add(&done_bytes, ext.length);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    uint64_t chunk_mib = 0;   /* 0 = whole device in one call */
    int nthreads = 1, opt;

    while ((opt = getopt(argc, argv, "c:j:")) != -1) {
        switch (opt) {
        case 'c': chunk_mib = strtoull(optarg, NULL, 10); break;
        case 'j': nthreads = atoi(optarg); break;
        default: goto usage;
        }
    }
    if (optind != argc - 1 || nthreads < 1) {
usage:
        fprintf(stderr, "usage: %s [-c chunk_MiB] [-j threads] /dev/rdiskN\n", argv[0]);
        return 1;
    }

    fd = open(argv[optind], O_RDWR);
    if (fd < 0) { perror("open"); return 1; }

    uint32_t bsz = 0;
    uint64_t bcnt = 0;
    if (ioctl(fd, DKIOCGETBLOCKSIZE, &bsz) < 0 ||
        ioctl(fd, DKIOCGETBLOCKCOUNT, &bcnt) < 0) {
        perror("ioctl(DKIOCGETBLOCK*)");
        return 1;
    }
    total = bcnt * bsz;
    chunk = chunk_mib ? chunk_mib << 20 : total;
    if (chunk % bsz) { fprintf(stderr, "chunk must be a multiple of %u B\n", bsz); return 1; }
    printf("%s: %.2f GB, chunk %llu MiB, %d thread(s)\n", argv[optind], total / 1e9,
           (unsigned long long)(chunk >> 20), nthreads);

    double t0 = now();
    pthread_t *th = calloc(nthreads, sizeof(*th));
    for (int i = 0; i < nthreads; i++)
        pthread_create(&th[i], NULL, worker, NULL);

    if (chunk < total) {
        while (!failed && done_bytes < total) {
            double t = now() - t0, gb = done_bytes / 1e9;
            printf("\r%5.1f%%  %.0f GB  %.1f GB/s  %.0f s",
                   100.0 * done_bytes / total, gb, t > 0 ? gb / t : 0, t);
            fflush(stdout);
            usleep(250000);
        }
    }
    for (int i = 0; i < nthreads; i++)
        pthread_join(th[i], NULL);

    printf("\n%s in %.2f s\n", failed ? "FAILED" : "done", now() - t0);
    close(fd);
    return failed;
}
