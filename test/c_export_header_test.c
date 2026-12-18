/*
 * @file c_export_header_test.c
 *
 * @brief Compiles an exported DDOP header as strict C99 and checks it against the DDOP file
 * @author Sujan Dumaru
 *
 * @copyright 2026 The Open-Agriculture developers
 */

#include "example_ddop.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The labels are left unused on purpose: including the header must not warn about them */

static uint32_t crc32_of(const uint8_t *data, size_t size)
{
	uint32_t crc = 0xFFFFFFFFu;
	size_t i;

	for (i = 0; i < size; i++)
	{
		int bit;
		crc ^= data[i];

		for (bit = 0; bit < 8; bit++)
		{
			crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
		}
	}
	return ~crc;
}

int main(int argc, char **argv)
{
	static uint8_t fileBytes[EXAMPLE_DDOP_SIZE + 1];
	size_t fileSize;
	FILE *file;

	if (3 != argc)
	{
		fprintf(stderr, "usage: %s <path to the exported .ddop> <task controller version>\n", argv[0]);
		return EXIT_FAILURE;
	}

	file = fopen(argv[1], "rb");

	if (NULL == file)
	{
		fprintf(stderr, "FAIL: cannot open %s\n", argv[1]);
		return EXIT_FAILURE;
	}
	fileSize = fread(fileBytes, 1, sizeof(fileBytes), file);
	fclose(file);

	if ((sizeof(EXAMPLE_DDOP_DATA) != EXAMPLE_DDOP_SIZE) || (EXAMPLE_DDOP_SIZE != fileSize) || (0 != memcmp(fileBytes, EXAMPLE_DDOP_DATA, fileSize)))
	{
		fprintf(stderr, "FAIL: the header's pool differs from %s\n", argv[1]);
		return EXIT_FAILURE;
	}

	if (EXAMPLE_DDOP_CRC32 != crc32_of(EXAMPLE_DDOP_DATA, EXAMPLE_DDOP_SIZE))
	{
		fprintf(stderr, "FAIL: the header's CRC-32 doesn't match its pool\n");
		return EXIT_FAILURE;
	}

	if ((unsigned long)EXAMPLE_DDOP_TC_VERSION != strtoul(argv[2], NULL, 10))
	{
		fprintf(stderr, "FAIL: the header says TC version %u\n", (unsigned)EXAMPLE_DDOP_TC_VERSION);
		return EXIT_FAILURE;
	}

	printf("PASS: the C header compiles and holds the %u bytes of %s\n", (unsigned)EXAMPLE_DDOP_SIZE, argv[1]);
	return EXIT_SUCCESS;
}
