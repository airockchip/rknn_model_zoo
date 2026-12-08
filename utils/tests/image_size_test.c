// SPDX-License-Identifier: Apache-2.0
// Host-only regression test for the public read_image() entry point.
#include "image_utils.h"
#include "stb_image_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <temporary-directory>\n", argv[0]);
        return 1;
    }

    const int channels[] = {1, 3, 4};
    const image_format_t formats[] = {IMAGE_FORMAT_GRAY8, IMAGE_FORMAT_RGB888, IMAGE_FORMAT_RGBA8888};
    unsigned char pixels[3 * 2 * 4];
    for (int i = 0; i < (int)sizeof(pixels); ++i) {
        pixels[i] = (unsigned char)(i * 7);
    }

    for (int channel_index = 0; channel_index < 3; ++channel_index) {
        const int channel = channels[channel_index];
        const int size = 3 * 2 * channel;
        char path[1024];
        snprintf(path, sizeof(path), "%s/image-size-%d.png", argv[1], channel);
        if (!stbi_write_png(path, 3, 2, channel, pixels, 0)) {
            fprintf(stderr, "Failed to create test PNG\n");
            return 1;
        }

        for (int preallocated = 0; preallocated < 2; ++preallocated) {
            image_buffer_t image = {0};
            image.size = -1;
            if (preallocated) {
                image.virt_addr = malloc(size);
                if (image.virt_addr == NULL) {
                    remove(path);
                    return 1;
                }
            }
            unsigned char *original_buffer = image.virt_addr;
            int status = read_image(path, &image);
            int valid = status == 0 && image.size == size && image.width == 3 && image.height == 2 &&
                        image.format == formats[channel_index] && image.virt_addr != NULL &&
                        (!preallocated || image.virt_addr == original_buffer) &&
                        memcmp(image.virt_addr, pixels, size) == 0;
            if (!valid) {
                fprintf(stderr, "channels=%d preallocated=%d: status=%d size=%d, expected %d\n",
                        channel, preallocated, status, image.size, size);
                free(image.virt_addr);
                remove(path);
                return 1;
            }
            free(image.virt_addr);
        }
        remove(path);
    }
    puts("PNG metadata and pixel data: all 6 cases passed");
    return 0;
}
