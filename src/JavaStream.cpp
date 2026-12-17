#include <stdexcept>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <sys/stat.h>

#include "JavaStream.h"
#include "CAppContainer.h"
#include "App.h"
#include "ZipFile.h"
#include "EmbeddedFonts.h"

namespace {
	uint32_t rd32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
	uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
	void wr32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

	struct Bmp8 {
		const uint8_t* file; int size; int width, height, stride, colors; uint32_t pixels; const uint8_t* palette;
		bool parse(const uint8_t* f, int s) {
			file = f; size = s;
			if (s < 54 || f[0] != 'B' || f[1] != 'M' || rd16(f + 28) != 8 || rd32(f + 30) != 0) {
				return false;
			}
			width = (int)rd32(f + 18); height = (int)rd32(f + 22);	// (bottom up: the game's are)
			colors = rd32(f + 46) ? (int)rd32(f + 46) : 256;
			pixels = rd32(f + 10); palette = f + 14 + rd32(f + 14); stride = (width + 3) & ~3;
			return width > 0 && height > 0 && colors <= 256 && palette + colors * 4 <= f + pixels && pixels + (uint32_t)stride * height <= (uint32_t)s;
		}
		const uint8_t* row(int y) const { return file + pixels + (size_t)stride * (height - 1 - y); }	// (y from the top)
	};
}

// [LOC] The Russian translation's Cyrillic cells (144 to 211) under the IPA's font: the IPA's picture as it is, and
// the rows below it from the translation's font (EmbeddedFonts.h). That one is a re-quantised copy of the whole font
// (other shades, the syringes' vials grey), so only its new rows are taken, in the IPA's palette: each of its colours
// becomes the IPA colour it stands on most in the cells both have, else the nearest one.
static void addCyrillicRows(uint8_t*& data, int& size, const unsigned char* extra, int extraSize) {
	Bmp8 ipa, cyr;
	if (!ipa.parse(data, size) || !cyr.parse(extra, extraSize) || cyr.width != ipa.width || cyr.height <= ipa.height) {
		return;
	}

	static int votes[256][256];
	std::memset(votes, 0, sizeof(votes));
	for (int y = 0; y < ipa.height; y++) {
		const uint8_t* a = ipa.row(y);
		const uint8_t* b = cyr.row(y);
		for (int x = 0; x < ipa.width; x++) {
			votes[b[x]][a[x]]++;
		}
	}
	uint8_t toIpa[256];
	for (int c = 0; c < 256; c++) {
		int best = -1, bestVotes = 0;
		for (int i = 0; i < ipa.colors; i++) {
			if (votes[c][i] > bestVotes) {
				bestVotes = votes[c][i];
				best = i;
			}
		}
		if (best < 0) {
			const uint8_t* rgb = c < cyr.colors ? cyr.palette + c * 4 : cyr.palette;
			int bestDistance = INT32_MAX;
			for (int i = 0; i < ipa.colors; i++) {
				const uint8_t* q = ipa.palette + i * 4;
				const int d = (rgb[0] - q[0]) * (rgb[0] - q[0]) + (rgb[1] - q[1]) * (rgb[1] - q[1]) + (rgb[2] - q[2]) * (rgb[2] - q[2]);
				if (d < bestDistance) {
					bestDistance = d;
					best = i;
				}
			}
		}
		toIpa[c] = (uint8_t)best;
	}

	const int height = cyr.height;
	const uint32_t newSize = ipa.pixels + (uint32_t)ipa.stride * height;
	uint8_t* out = (uint8_t*)std::malloc(newSize);
	if (out == nullptr) {
		return;
	}
	std::memcpy(out, data, ipa.pixels);
	wr32(out + 2, newSize);
	wr32(out + 22, (uint32_t)height);
	wr32(out + 34, (uint32_t)ipa.stride * height);
	for (int y = 0; y < height; y++) {
		uint8_t* dst = out + ipa.pixels + (size_t)ipa.stride * (height - 1 - y);
		if (y < ipa.height) {
			std::memcpy(dst, ipa.row(y), ipa.stride);
		}
		else {
			const uint8_t* src = cyr.row(y);
			for (int x = 0; x < ipa.width; x++) {
				dst[x] = toIpa[src[x]];
			}
			std::memset(dst + ipa.width, 0, ipa.stride - ipa.width);
		}
	}
	std::free(data);
	data = out;
	size = (int)newSize;
}

// ------------------
// InputStream Class
// ------------------

InputStream::InputStream() {
	//printf("InputStream::init\n");
	this->data = nullptr;
	this->field_0x4 = 0;
	this->cursor = 0;
	this->field_0x0 = 0;
	this->file = nullptr;
	this->field_0x28 = 0;
}

InputStream::~InputStream() {
	this->dispose();
}

// (it was called as IS.~InputStream(), and the object destroyed again at the end of its scope: the destructor's
// stores of nullptr are dead to the optimiser, so the second freed the same buffers again)
void InputStream::dispose() {
	if (this->file) {
		fclose(this->file);
		this->file = nullptr;
	}

	if (this->data) {
		free(this->data);
		this->data = nullptr;
	}
}

bool InputStream::loadResource(const char* fileName)
{
	return loadFile(fileName, LT_RESOURCE);
}

bool InputStream::loadFile(const char* fileName, int loadType) {
	char namePath[2048];
	this->cursor = 0;

	if (loadType == LT_RESOURCE) {
		strncpy(namePath, "Payload/Wolf...RPG.app/Packages/", sizeof(namePath));
		strncat(namePath, fileName, sizeof(namePath) - strlen(namePath) - 1);
		//printf("namePath %s\n", namePath);

		this->data = CAppContainer::getInstance()->zipFile->readZipFileEntry(namePath, &this->fileSize);
		if (this->data) {
			const unsigned char* cyrillicFont = nullptr;
			int cyrillicFontSize = 0;
			if (getEmbeddedFont(fileName, &cyrillicFont, &cyrillicFontSize)) {
				addCyrillicRows(this->data, this->fileSize, cyrillicFont, cyrillicFontSize);
			}
			return true;
		}
	}
	else if (loadType == LT_SOUND_RESOURCE) { // [GEC]
		strncpy(namePath, "Payload/Wolf...RPG.app/Packages/sounds/", sizeof(namePath));
		strncat(namePath, fileName, sizeof(namePath) - strlen(namePath) - 1);
		//printf("namePath %s\n", namePath);

		this->data = CAppContainer::getInstance()->zipFile->readZipFileEntry(namePath, &this->fileSize);
		if (this->data) {
			return true;
		}
	}
	else if (loadType == LT_FILE) {
		strcpy(namePath, dir);
		strcat(namePath, "/");
		strcat(namePath, fileName);

		this->file = fopen(namePath, "rb");

		if (this->file != nullptr) {
			fseek(this->file, 0, SEEK_END);
			this->fileSize = ftell(this->file);
			fseek(this->file, 0, SEEK_SET);
			this->data = (uint8_t*)malloc(this->fileSize);
			fread(this->data, sizeof(uint8_t), this->fileSize, this->file);

			if (ferror(this->file)) {
				CAppContainer::getInstance()->app->Error( "Error Reading File!\n");
				return false;
			}

			if (this->file) {
				fclose(this->file);
				this->file = nullptr;
			}

			if (this->data) {
				return true;
			}
		}
		else {
			//CAppContainer::getInstance()->app->Error("Error Openeing File: %s\n", namePath);
		}
	}
	else {
		CAppContainer::getInstance()->app->Error("File does not exist\n");
	}

	return false;
}

void InputStream::close() {
	if (this->file) {
		fclose(this->file);
		this->file = nullptr;
	}
}

// (bounded: a file shorter than its reader expects - an older or cut short config or save - was read on past
// its end, into whatever the heap had there; past it, reads give zeroes)
uint8_t InputStream::byteAt(int i)
{
	if (this->data && (int64_t)this->cursor + i < (int64_t)this->fileSize) {
		return this->data[this->cursor + i];
	}
	return 0;
}

int InputStream::readInt()
{
	int ch1 = this->byteAt(3);
	int ch2 = this->byteAt(2);
	int ch3 = this->byteAt(1);
	int ch4 = this->byteAt(0);
	this->cursor += sizeof(int32_t);
	return (int) ((ch1 << 24 & 0xFF000000) + (ch2 << 16 & 0xFF0000) + (ch3 << 8 & 0xFF00) + (ch4 << 0 & 0xFF));
}

int InputStream::readShort()
{
	int ch1 = this->byteAt(1);
	int ch2 = this->byteAt(0);
	this->cursor += sizeof(int16_t);
	return (short)((ch1 << 8 & 0xFF00) + (ch2 << 0 & 0xFF));
}

bool InputStream::readBoolean()
{
	uint8_t ch1 = this->byteAt(0);
	this->cursor += sizeof(int8_t);
	return (bool)((ch1 != 0) ? true : false);
}

uint8_t InputStream::readByte()
{
	uint8_t ch1 = this->byteAt(0);
	this->cursor += sizeof(int8_t);
	return ch1;
}

uint8_t InputStream::readUnsignedByte()
{
	uint8_t ch1 = this->byteAt(0);
	this->cursor += sizeof(int8_t);
	return ch1;
}

int InputStream::readSignedByte()
{
	uint8_t ch1 = this->byteAt(0);
	this->cursor += sizeof(int8_t);
	return (int)((char)ch1);
}

void InputStream::read(uint8_t* dest, int off, int size) {
	for (int i = 0; i < size; i++) {
		if (this->cursor >= this->fileSize) {
			break;
		}
		dest[off + i] = this->data[this->cursor + 0];
		this->cursor++;
	}
}


// -------------------
// OutputStream Class
// -------------------

OutputStream::OutputStream() {
	//printf("OutputStream::init\n");
	this->buffer = nullptr;
	this->writeBuff = nullptr;
	this->file = nullptr;
	this->App = CAppContainer::getInstance()->app;;
	this->field_0x24_ = -1;
	this->written = 0;
	this->flushCount = 0;
	this->isOpen = false;
	this->noWrite = false;
}

OutputStream::~OutputStream() {
	this->dispose();
}

// (it was called as IS.~OutputStream(), and the object destroyed again at the end of its scope: the destructor's
// stores of nullptr are dead to the optimiser, so the second freed the same buffers again)
void OutputStream::dispose() {
	this->close();

	if (this->writeBuff) {
		free(this->writeBuff);
		this->writeBuff = nullptr;
	}

	if (this->buffer != nullptr) {
		free(this->buffer);
		this->buffer = nullptr;
	}
}

int OutputStream::openFile(const char* fileName, int openMode) {
	char namePath[2060];

	struct stat sb;
	if (stat(dir, &sb)) {
		char command[128];
		strcpy(command, "mkdir ");
		strcat(command, "\"");
		strcat(command, dir);
		strcat(command, "\"");
		//printf("command %s\n", command);
		system(command);
	}

	strcpy(namePath, dir);
	strcat(namePath, "/");
	strcat(namePath, fileName);

	//printf("output file: %s\n", namePath);
	this->buffer = (uint8_t*)malloc(512);
	memset(this->buffer, 0, 512);

	if (this->file != nullptr) {
		this->isOpen = true;
		return 0;
	}

	this->isOpen = false;
	if (this->noWrite != false) {
		return 1;
	}

	switch (openMode)
	{
	case 1:
		this->file = fopen(namePath, "wb");
		break;
	case 2:
		this->file = fopen(namePath, "rb");
		break;
	case 3:
		this->file = fopen(namePath, "w+b");
		break;
	default:
		return 0;
	}

	if (this->file != nullptr) {
		fseek(this->file, 0, SEEK_END);
		this->fileSize = ftell(this->file);
		fseek(this->file, 0, SEEK_SET);
		this->writeBuff = (uint8_t*)malloc(this->fileSize);
		return 1;
	}

	return 0;
}

void OutputStream::close()
{
	this->flush();
	if (this->file != nullptr) {
		fclose(this->file);
		this->file = nullptr;
	}

	if (this->buffer != nullptr) {
		free(this->buffer);
		this->buffer = nullptr;
	}
}

int OutputStream::flush()
{
	if (this->written == 0) {
		return 1;
	}

	this->flushCount += this->written;

	if (!this->noWrite) {
		if (fwrite(this->buffer, sizeof(uint8_t), this->written, this->file) <= 0) {
			return 0;
		}
	}

	this->written = 0;
	return 1;
}

void OutputStream::writeInt(int i)
{
	if ((256 - this->written) < sizeof(uint32_t)) {
		if (this->flush() == 0) {
			return;
		}
	}

	this->buffer[this->written++] = (uint8_t)(i & 0xFF);
	this->buffer[this->written++] = (uint8_t)(i >> 8 & 0xFF);
	this->buffer[this->written++] = (uint8_t)(i >> 16 & 0xFF);
	this->buffer[this->written++] = (uint8_t)(i >> 24 & 0xFF);
}

void OutputStream::writeShort(int16_t i)
{
	if ((256U - this->written) < sizeof(uint16_t)) {
		if (this->flush() == 0) {
			return;
		}
	}

	this->buffer[this->written++] = (uint8_t)(i & 0xFF);
	this->buffer[this->written++] = (uint8_t)(i >> 8 & 0xFF);
}

void OutputStream::writeByte(uint8_t i)
{
	if ((256U - this->written) < sizeof(uint8_t)) {
		if (this->flush() == 0) {
			return;
		}
	}

	this->buffer[this->written++] = (uint8_t)(i & 0xFF);
}

void OutputStream::writeBoolean(bool b)
{
	if ((256U - this->written) < sizeof(uint8_t)) {
		if (this->flush() == 0) {
			return;
		}
	}

	this->buffer[this->written++] = (uint8_t)(b);
}

void OutputStream::write(uint8_t* buff, int off, int size)
{
	int _written = this->written;
	if ((uint32_t)(_written + size) >= 256) {
		int count = 256 - _written;
		memcpy(&this->buffer[_written], &buff[off], count);
		this->written += count;
		size -= count;
		off += count;
		if (this->flush() == 0) {
			return;
		}
	}

	memcpy(&this->buffer[_written], &buff[off], size);
	this->written += size;
}
