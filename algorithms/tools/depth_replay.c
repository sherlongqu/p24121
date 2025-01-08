/*
 * depth_replay — run the production depth pipeline over a CSV log.
 *
 * Input columns (no header required):
 *   p_water_mbar, p_air_mbar, water_temp_c, dt_s
 *
 * Output columns:
 *   index, raw_m, depth_m, velocity_mps, quality, stable
 *
 * Build: make -C algorithms tools
 */
#include "depth/depth_pipeline.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    depth_pipeline_config_t config;
    depth_pipeline_t pipeline;
    depth_output_t output;
    FILE *file = stdin;
    char line[256];
    unsigned long index = 0;

    if (argc > 2) {
        fprintf(stderr, "usage: %s [csv-file]\n", argv[0]);
        return 1;
    }
    if (argc == 2) {
        file = fopen(argv[1], "r");
        if (file == NULL) {
            perror(argv[1]);
            return 1;
        }
    }

    depth_pipeline_config_default(&config);
    depth_pipeline_init(&pipeline, &config);

    printf("index,raw_m,depth_m,velocity_mps,quality,stable\n");
    while (fgets(line, sizeof(line), file) != NULL) {
        float water;
        float air;
        float temp;
        float dt;
        char *cursor = line;

        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        if (strstr(line, "p_water") != NULL) {
            continue;
        }

        water = strtof(cursor, &cursor);
        if (cursor == line || *cursor != ',') {
            continue;
        }
        cursor++;
        air = strtof(cursor, &cursor);
        if (*cursor != ',') {
            continue;
        }
        cursor++;
        temp = strtof(cursor, &cursor);
        if (*cursor != ',') {
            continue;
        }
        cursor++;
        dt = strtof(cursor, &cursor);

        if (depth_pipeline_push(&pipeline, water, air, temp, dt, &output) != 0) {
            fprintf(stderr, "line %lu: invalid sample\n", index + 1);
            continue;
        }

        printf("%lu,%.4f,%.4f,%.4f,%.3f,%d\n", index++, output.raw_depth_m,
               output.depth_m, output.velocity_mps, output.quality,
               output.stable ? 1 : 0);
    }

    if (file != stdin) {
        fclose(file);
    }
    return 0;
}
