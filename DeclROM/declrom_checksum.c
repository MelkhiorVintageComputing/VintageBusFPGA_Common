/* declrom_checksum.c

   Computes and inserts the 32-bit "CRC" checksum of a Macintosh declaration
   ROM (NuBus cards, but also PDS cards using the same format block). It is not
   a standard CRC, but the simpler checksum described in "Designing Cards and
   Drivers for the Macintosh Family": for each byte, rotate the sum left by one
   bit, then add the byte; the CRC field itself counts as zero.
   Also places the ROM at the end of a fixed-size output file.

   Plain C replacement for ns816-declrom's nubus_checksum (C++, Abseil, gflags,
   glog), with the same command line:

     declrom_checksum --input_file infile --output_file outfile
        [--output_size N]

   (the "--flag=value" form is accepted too).

   infile is a raw binary file with a declaration ROM image at its end. The
   program checks the format block (ROM length, test pattern, format), then
   computes the checksum and writes outfile with it in the CRC field.

   If output_size is omitted (or 0), it defaults to the input file size.
   Otherwise, it must be at least the ROM length, and zeros are added at the
   beginning of the output file.

   Difference: nubus_checksum writes the format and revision level bytes back
   swapped; here they are written back where they were read (identical output
   whenever both are 1, the usual case).
*/

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FORMAT_LENGTH 20
#define TEST_PATTERN  0x5a932bc7u

static const char *progname = "declrom_checksum";

static void fatal(const char *msg, const char *arg) {
	fprintf(stderr, "%s: %s%s%s\n", progname, msg, arg ? " " : "", arg ? arg : "");
	exit(1);
}

static uint32_t get32(const unsigned char *p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void put32(unsigned char *p, uint32_t v) {
	p[0] = (v >> 24) & 0xff;
	p[1] = (v >> 16) & 0xff;
	p[2] = (v >>  8) & 0xff;
	p[3] = v & 0xff;
}

/* "--name value" or "--name=value"; returns the value or NULL if argv[*i] isn't --name */
static const char *flag_value(int argc, char **argv, int *i, const char *name) {
	size_t n = strlen(name);
	const char *a = argv[*i];
	if (strncmp(a, "--", 2) != 0 || strncmp(a + 2, name, n) != 0)
		return NULL;
	if (a[2 + n] == '=')
		return a + 3 + n;
	if (a[2 + n] != '\0')
		return NULL;
	if (*i + 1 >= argc)
		fatal("missing value for", a);
	(*i)++;
	return argv[*i];
}

int main(int argc, char **argv) {
	const char *input_name = NULL, *output_name = NULL, *v;
	long output_size = 0;
	int i;

	for (i = 1; i < argc; i++) {
		if ((v = flag_value(argc, argv, &i, "input_file")))
			input_name = v;
		else if ((v = flag_value(argc, argv, &i, "output_file")))
			output_name = v;
		else if ((v = flag_value(argc, argv, &i, "output_size"))) {
			char *end;
			output_size = strtol(v, &end, 0);
			if (*v == '\0' || *end != '\0' || output_size < 0)
				fatal("--output_size must be a positive number, not", v);
		} else
			fatal("unknown argument", argv[i]);
	}
	if (!input_name || !output_name || !*input_name || !*output_name)
		fatal("must specify --input_file and --output_file", NULL);

	/* read the whole input */
	FILE *in = fopen(input_name, "rb");
	if (!in)
		fatal("error opening", input_name);
	if (fseek(in, 0, SEEK_END) != 0)
		fatal("error seeking", input_name);
	long input_length = ftell(in);
	if (input_length < 0 || fseek(in, 0, SEEK_SET) != 0)
		fatal("error seeking", input_name);
	unsigned char *input = malloc(input_length ? input_length : 1);
	if (!input)
		fatal("out of memory", NULL);
	if (fread(input, 1, input_length, in) != (size_t)input_length)
		fatal("error reading", input_name);
	fclose(in);

	/* the format block, at the very end */
	if (input_length < FORMAT_LENGTH)
		fatal("input too short to contain a format block:", input_name);
	unsigned char *fb = input + input_length - FORMAT_LENGTH;
	uint32_t directory_offset = get32(fb + 0);
	uint32_t rom_length       = get32(fb + 4);
	/* fb + 8: CRC, recomputed */
	/* fb + 12: revision level, fb + 13: format */
	uint32_t test_pattern     = get32(fb + 14);
	/* fb + 18: reserved, fb + 19: byte lanes */

	if (test_pattern != TEST_PATTERN) {
		fprintf(stderr, "%s: test pattern incorrect: 0x%08x\n", progname, test_pattern);
		fatal("does not appear to be a declaration ROM:", input_name);
	}
	if (directory_offset & 0xff000000u) {
		fprintf(stderr, "%s: directory offset upper byte looks invalid: 0x%02x\n", progname, directory_offset >> 24);
		fatal("does not appear to be a declaration ROM:", input_name);
	}
	if (rom_length < FORMAT_LENGTH) {
		fprintf(stderr, "%s: ROM length %u too short to hold the format block\n", progname, rom_length);
		fatal("does not appear to be a declaration ROM:", input_name);
	}
	if (rom_length > (uint32_t)input_length) {
		fprintf(stderr, "%s: ROM length %u larger than the file (%ld)\n", progname, rom_length, input_length);
		fatal("does not appear to be a declaration ROM:", input_name);
	}
	if (fb[18] != 0)
		fprintf(stderr, "%s: warning: non-zero reserved byte 0x%02x\n", progname, fb[18]);
	if (fb[13] != 1) {
		fprintf(stderr, "%s: unexpected format %u\n", progname, fb[13]);
		fatal("does not appear to be a declaration ROM:", input_name);
	}

	/* the ROM is the last rom_length bytes; the CRC field is 12 bytes from its end */
	unsigned char *rom = input + input_length - rom_length;
	uint32_t crc_offset = rom_length - 12;
	uint32_t crc = 0;
	for (uint32_t j = 0; j < rom_length; j++) {
		uint8_t byte = (j >= crc_offset && j < crc_offset + 4) ? 0 : rom[j];
		crc = ((crc << 1) | (crc >> 31)) + byte; /* ROL.L #1, then add */
	}
	fprintf(stderr, "%s: computed CRC: 0x%08x\n", progname, crc);
	put32(rom + crc_offset, crc);

	/* output: zeros, then the ROM */
	if (output_size == 0)
		output_size = input_length;
	if ((uint32_t)output_size < rom_length) {
		fprintf(stderr, "%s: --output_size %ld insufficient for %u bytes of ROM\n", progname, output_size, rom_length);
		exit(1);
	}
	if (output_size < input_length)
		fatal("--output_size must be at least the input length", NULL);
	FILE *out = fopen(output_name, "wb");
	if (!out)
		fatal("error opening output", output_name);
	for (long k = 0; k < output_size - (long)rom_length; k++)
		if (fputc(0, out) == EOF)
			fatal("error writing", output_name);
	if (fwrite(rom, 1, rom_length, out) != rom_length)
		fatal("error writing", output_name);
	if (fclose(out) != 0)
		fatal("error closing output", output_name);

	free(input);
	return 0;
}
