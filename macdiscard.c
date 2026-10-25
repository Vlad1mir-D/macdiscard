// macdiscard: blkdiscard-like whole-device UNMAP/TRIM for macOS
// usage: sudo ./macdiscard /dev/rdiskN
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/disk.h>

#define CHUNK (1ULL << 30)   /* 1 GiB per ioctl */

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s /dev/rdiskN\n", argv[0]);
        return 1;
    }
    int fd = open(argv[1], O_RDWR);
    if (fd < 0) { perror("open"); return 1; }

    uint32_t bsz = 0;
    uint64_t bcnt = 0;
    if (ioctl(fd, DKIOCGETBLOCKSIZE, &bsz) < 0 ||
        ioctl(fd, DKIOCGETBLOCKCOUNT, &bcnt) < 0) {
        perror("ioctl(DKIOCGETBLOCK*)");
        return 1;
    }
    uint64_t total = bcnt * bsz;
    printf("%s: %llu blocks x %u B = %.2f GB\n", argv[1],
           (unsigned long long)bcnt, bsz, total / 1e9);

    for (uint64_t off = 0; off < total; off += CHUNK) {
        dk_extent_t ext = { .offset = off,
                            .length = (total - off < CHUNK) ? total - off : CHUNK };
        dk_unmap_t um;
        memset(&um, 0, sizeof(um));
        um.extents = &ext;
        um.extentsCount = 1;
        if (ioctl(fd, DKIOCUNMAP, &um) < 0) {
            fprintf(stderr, "\nDKIOCUNMAP at offset %llu failed: %s\n",
                    (unsigned long long)off, strerror(errno));
            return 1;
        }
        printf("\r%5.1f%%", 100.0 * (off + ext.length) / total);
        fflush(stdout);
    }
    printf("\ndone\n");
    close(fd);
    return 0;
}
