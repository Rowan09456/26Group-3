/* Compile this file instead of either bme280_spi.c.
 * All shared operations are reused except the incorrect calibration reader.
 */
#define read_compensation_parameters group3_unused_shared_calibration_reader
#include "Shared/Drivers/bme280_spi.c"
#include <stdint.h>
#undef read_compensation_parameters

/* Preserve the corrected calibration reader from the original local driver. */
void read_compensation_parameters() 
{
    uint8_t buffer[26];

    read_registers(0x88, buffer, 26);

    dig_T1 = buffer[0] | (buffer[1] << 8);
    dig_T2 = buffer[2] | (buffer[3] << 8);
    dig_T3 = buffer[4] | (buffer[5] << 8);

    dig_P1 = buffer[6] | (buffer[7] << 8);
    dig_P2 = buffer[8] | (buffer[9] << 8);
    dig_P3 = buffer[10] | (buffer[11] << 8);
    dig_P4 = buffer[12] | (buffer[13] << 8);
    dig_P5 = buffer[14] | (buffer[15] << 8);
    dig_P6 = buffer[16] | (buffer[17] << 8);
    dig_P7 = buffer[18] | (buffer[19] << 8);
    dig_P8 = buffer[20] | (buffer[21] << 8);
    dig_P9 = buffer[22] | (buffer[23] << 8);

    dig_H1 = buffer[25];

    read_registers(0xE1, buffer, 7);

    dig_H2 = (int16_t)(buffer[0] | (buffer[1] << 8));
    dig_H3 = buffer[2];

    int16_t h4 = (buffer[3] << 4) | (buffer[4] & 0x0F);
    int16_t h5 = (buffer[5] << 4) | (buffer[4] >> 4);

    dig_H4 = (h4 >= 2048) ? h4 - 4096 : h4;
    dig_H5 = (h5 >= 2048) ? h5 - 4096 : h5;
    dig_H6 = (int8_t)buffer[6];
}

