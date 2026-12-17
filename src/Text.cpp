#include <atomic>
#include <stdexcept>
#include "Bits.h"
#include <cstring>

#include "CAppContainer.h"
#include "App.h"
#include "Text.h"
#include "JavaStream.h"
#include "Resource.h"
#include "MenuStrings.h"
#include "Entity.h"
#include "SDL_log.h"
#include <locale>
#include <codecvt>
#include <string>
#if ANDROID
#include "algorithm"
#endif

#include "RuData.h"

// --------------------
// Localization Class
// --------------------
constexpr char* Localization::STRINGS_MENUS[4][49];

static std::atomic<bool> g_enableSDLTTF(false);	// (read on every platform, set from android's side: on the java side's thread)
static std::atomic<bool> g_enableMachineTranslation(false);
static std::atomic<bool> g_preferRussianLanguage(false);	// [LOC] the language before the config has one (the phone's)
bool Localization::cyrillicText = false;

#if ANDROID
extern "C"{
__attribute__((used)) __attribute__((visibility("default")))
void setEnableSDLTTFState (const int enableSDLTTF){   // (an int: JNA passes a java 'boolean' as a 32 bit int)
    g_enableSDLTTF = (enableSDLTTF != 0);
}
__attribute__((used)) __attribute__((visibility("default")))
void setEnableMachineTranslationState (const int enableMachineTranslation){
    g_enableMachineTranslation = (enableMachineTranslation != 0);
}
__attribute__((used)) __attribute__((visibility("default")))
void setPreferRussianLanguageState (const int preferRussianLanguage){
    g_preferRussianLanguage = (preferRussianLanguage != 0);
}
}
#endif

Localization::Localization() {
	memset(this, 0, sizeof(Localization));
    enableMachineTextTranslation = g_enableMachineTranslation;
    enableSDLTTF = g_enableSDLTTF || enableMachineTextTranslation;	// (setLanguage sets it again: machine translation takes English only)
}

Localization::~Localization() {
}

bool Localization::startup() {
	//printf("Localization::startup\n");
	this->text = new char* [Strings::FILE_MAX]();
	this->textMap =  new uint16_t* [Strings::FILE_MAX]();

	/*for (int i = 0; i < (Strings::FILE_MAX); ++i) {
		this->text[i] = nullptr;
		this->textMap[i] = nullptr;
	}*/

	this->dynamicArgs = new Text(4096);
	this->scratchBuffers[0] = new Text(2048);
	this->scratchBuffers[1] = new Text(2048);
	this->scratchBuffers[2] = new Text(2048);
	this->scratchBuffers[3] = new Text(2048);
	this->scratchBuffers[4] = new Text(2048);
	this->scratchBuffers[5] = new Text(2048);
	this->scratchBuffers[6] = new Text(2048);


	this->textCount[Strings::FILE_BOOKSTRINGS] = (BookStrings::MAX + 1);
	this->textCount[Strings::FILE_CODESTRINGS] = (CodeStrings::MAX + 1);
	this->textCount[Strings::FILE_ENTITYSTRINGS] = (EntityStrings::MAX + 1);
	this->textCount[Strings::FILE_FILESTRINGS] = (FileStrings::MAX + 1);
	this->textCount[Strings::FILE_MEDALSTRINGS] = (MedalStrings::MAX + 1);
	this->textCount[Strings::FILE_MENUSTRINGS] = (MenuStrings::MAX + 1);
	this->textCount[Strings::FILE_M_01] = 125;
	this->textCount[Strings::FILE_M_02] = 79;
	this->textCount[Strings::FILE_M_03] = 65;
	this->textCount[Strings::FILE_M_04] = 102;
	this->textCount[Strings::FILE_M_05] = 27;
	this->textCount[Strings::FILE_M_06] = 66;
	this->textCount[Strings::FILE_M_07] = 75;
	this->textCount[Strings::FILE_M_08] = 63;
	this->textCount[Strings::FILE_M_09] = 63;
	this->textCount[Strings::FILE_M_TEST] = 8;
	this->textCount[Strings::FILE_TRANSLATIONS] = (Translations::MAX + 1);

	this->loadRussianData();

	this->beginTextLoading();

	for (int i = 0; i < 4; ++i) {
		for (int j = 0; j < Strings::FILE_MAX; ++j) {
			this->textSizes[j] = std::max(this->textSizes[j], this->textIndex[(j + i * Strings::FILE_MAX) * 3 + 2]);
		}
	}

	int totalStrings, totalBytes, totalLanguages = 0;
	for (const auto& lang : Localization::STRINGS_MENUS) { // Itera por cada idioma
		totalStrings = 0;
		totalBytes = 0;
		for (const char* str : lang) { // Itera por cada cadena
			totalStrings++;
			totalBytes += strlen(str) + 1; // Suma la longitud de cada cadena
		}

		this->textSizes[Strings::FILE_MENUSTRINGS] = std::max(this->textSizes[Strings::FILE_MENUSTRINGS], this->textIndex[(Strings::FILE_MENUSTRINGS + totalLanguages * Strings::FILE_MAX) * 3 + 2] + totalBytes);
		totalLanguages++;
	}

	this->textCount[Strings::FILE_MENUSTRINGS] += totalStrings;

	if (this->ruDataLoaded) {
		for (int i = 0; i < (Strings::FILE_MAX); ++i) {
			this->textSizes[i] = std::max(this->textSizes[i], this->ruTextSize[i]);
			this->textCount[i] = std::max(this->textCount[i], this->ruTextCount[i]);
		}
	}

	this->finishTextLoading();

	this->allocateText(Strings::FILE_BOOKSTRINGS);
	this->allocateText(Strings::FILE_CODESTRINGS);
	this->allocateText(Strings::FILE_ENTITYSTRINGS);
	this->allocateText(Strings::FILE_MEDALSTRINGS);
	this->allocateText(Strings::FILE_MENUSTRINGS);
	this->allocateText(Strings::FILE_TRANSLATIONS);
	this->defaultLanguage = (g_preferRussianLanguage && this->hasLanguage(Languages::RUSSIAN)) ? Languages::RUSSIAN : Languages::ENGLISH;
	Localization::cyrillicText = (this->defaultLanguage == Languages::RUSSIAN);
	this->enableSDLTTF = g_enableSDLTTF || (this->enableMachineTextTranslation && this->defaultLanguage == Languages::ENGLISH);

	this->beginTextLoading();
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_BOOKSTRINGS);
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_CODESTRINGS);
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_ENTITYSTRINGS);
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_MEDALSTRINGS);
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_MENUSTRINGS);
	this->loadTextFromIndex(this->defaultLanguage, Strings::FILE_TRANSLATIONS);
	this->finishTextLoading();

	this->resetTextArgs();
	return true;
}

bool Localization::isSpace(char32_t c) {
	return c == ' ' || c == '\n' || c == '|' || c == '\r' || c == '\t';
}
bool Localization::isDigit(char32_t c) {
	return c >= '0' && c <= '9';
}

char32_t Localization::toLower(char32_t c) {
	if ((c >= U'A' && c <= U'Z') || (c >= U'\u0410' && c <= U'\u042F')) {
		return c + 32;
	}
	return c == U'\u0401' ? U'\u0451' : c;
}

char32_t Localization::toUpper(char32_t c) {
	if ((c >= U'a' && c <= U'z') || (c >= U'\u0430' && c <= U'\u044F')) {
		return c - 32;
	}
	return c == U'\u0451' ? U'\u0401' : c;
}

char32_t Localization::toChar32(char c) {
	const uint8_t byte = (uint8_t)c;	// (char is signed on some platforms)
	if (!Localization::cyrillicText || byte < 0xA8) {
		return byte;
	}
	if (byte >= 0xC0) {
		return U'\u0410' + (byte - 0xC0);	// A to ya
	}
	if (byte == 0xA8) {
		return U'\u0401';	// Yo
	}
	if (byte == 0xB8) {
		return U'\u0451';	// yo
	}
	return byte;	// (guillemets: the same code points; the rest are the game's own icons)
}

bool Localization::hasLanguage(int language) const {
	return language >= 0 && language < Languages::MAX && (language != Languages::RUSSIAN || this->ruDataLoaded);
}

Text* Localization::getSmallBuffer() {
	for (int i = (Localization::MAXBUFFERS-1); i >= 0; --i) {
		if ((this->bufferFlags & bit32(i)) == 0x0) {
			this->bufferFlags |= bit32(i);
			return this->scratchBuffers[i];
		}
	}
	return nullptr;
}

Text* Localization::getFatalErrorBuffer() {
	this->scratchBuffers[0]->setLength(0);
	return this->scratchBuffers[0];
}

Text* Localization::getLargeBuffer() {
	for (int i = 0; i < (Localization::MAXBUFFERS); ++i) {
		if ((this->bufferFlags & bit32(i)) == 0x0) {
			this->bufferFlags |= bit32(i);
			return this->scratchBuffers[i];
		}
	}
	return nullptr;
}

void Localization::freeAllBuffers() {
	this->bufferFlags = 0;
	for (int i = 0; i < (Localization::MAXBUFFERS); ++i) {
		this->scratchBuffers[i]->setLength(0);
	}
}

void Localization::allocateText(int index) {
	// (zeroed, one byte more: an entry one language has and another lacks reads as empty, not as the heap)
	this->text[index] = new char[this->textSizes[index] + 1]();
	this->textMap[index] = new uint16_t[this->textCount[index] + 2]();
}

void Localization::unloadText(int index) {
	if (this->text[index]) {
		delete[] this->text[index];
		this->text[index] = nullptr;
	}

	if (this->textMap[index]) {
		delete[] this->textMap[index];
		this->textMap[index] = nullptr;
	}
}

void Localization::setLanguage(int language) {
    // [LOC] (machine translation goes on in English only: Text::translateText)
    this->defaultLanguage = this->hasLanguage(language) ? language : Languages::ENGLISH;
    Localization::cyrillicText = (this->defaultLanguage == Languages::RUSSIAN);
    this->enableSDLTTF = g_enableSDLTTF || (this->enableMachineTextTranslation && this->defaultLanguage == Languages::ENGLISH);
	this->beginTextLoading();
	for (int i = 0; i < (Strings::FILE_MAX); ++i) {
		if (this->text[i] != nullptr) {
			this->loadTextFromIndex(this->defaultLanguage, i);
		}
	}
	this->finishTextLoading();
}

void Localization::beginTextLoading() {
	Applet* app = CAppContainer::getInstance()->app;

	this->textIndex = app->resource->loadFileIndex(Resources::RES_STRINGS_IDX_GZ);
	this->textLastType = -1;
	this->textCurChunk = -1;
	this->textChunkStream = new InputStream();
}

void Localization::finishTextLoading() {

	if (this->textIndex != nullptr) {
		delete[] this->textIndex;
	}
	this->textIndex = nullptr;

	if (this->textChunkStream != nullptr) {	// (it closed it before this check, and destroyed it twice: by hand, then by delete)
		this->textChunkStream->close();
		delete this->textChunkStream;
	}
	this->textChunkStream = nullptr;
}

void Localization::loadTextFromIndex(int i, int textLastType) {
	Applet* app = CAppContainer::getInstance()->app;

	if (i == Languages::RUSSIAN) {
		this->loadRussianTable(textLastType);
		return;
	}

	if (textLastType < this->textLastType) {
		app->Error(87); // ERR_STRINGTABLE
	}

	this->textLastType = textLastType;
	int n2 = this->textIndex[(textLastType + i * Strings::FILE_MAX) * 3 + 0];
	int n3 = this->textIndex[(textLastType + i * Strings::FILE_MAX) * 3 + 1];
	int n4 = this->textIndex[(textLastType + i * Strings::FILE_MAX) * 3 + 2];
	if (this->textCurChunk != n2) {
		this->textChunkStream->loadFile(Resources::RES_STRINGS_ARRAY[n2], InputStream::LOADTYPE_RESOURCE);
		this->textCurOffset = 0;
		this->textCurChunk = n2;
	}
	if (n3 != this->textCurOffset) {
		app->resource->bufSkip(this->textChunkStream, n3 - this->textCurOffset, false);
		this->textCurOffset += n3 - this->textCurOffset;
	}

	app->resource->readByteArray(this->textChunkStream, (uint8_t*)this->text[textLastType], 0, n4);
	this->textCurOffset += n4;

	int strSize, totalBytes = 0;
	if (textLastType == Strings::FILE_MENUSTRINGS) {
		char* strText = this->text[textLastType] + n4;
		for (const char* str : Localization::STRINGS_MENUS[i]) { // Itera por cada cadena
			strSize = strlen(str);
			totalBytes += strSize; // Suma la longitud de cada cadena
			strncpy(strText, str, strSize);
			strText += strSize;
			*strText++ = 0;
			totalBytes += 1;
		}
	}

	uint16_t* textMap = this->textMap[textLastType];
	char* text = this->text[textLastType];
	int j = 0;
	textMap[j++] = 0;
	for (int i = 0; i < n4 + totalBytes; ++i) {
		/*if (i == 0) {
			printf("[%d][%d][%d] %s\n", n2, textLastType, j-1, &text[i]);
		}*/
		if (text[i] == 0) {
			//printf("[%d][%d][%d] %s\n",n2, textLastType, j, &text[i + 1]);
			textMap[j++] = (short)(i + 1);
		}
	}
}

void Localization::loadText(int index)
{
	this->allocateText(index);
	this->beginTextLoading();
	this->loadTextFromIndex(this->defaultLanguage, index);
	this->finishTextLoading();
}

void Localization::resetTextArgs()
{
	this->numTextArgs = 0;
	this->dynamicArgs->setLength(0);
}

void Localization::addTextArg(char c) {
	Applet* app = CAppContainer::getInstance()->app;
	if (this->numTextArgs + 1 >= 50) {
		app->Error("Added too many String Args");
	}
	this->dynamicArgs->append(c);
	this->argIndex[this->numTextArgs++] = (int16_t)this->dynamicArgs->length();
}

void Localization::addTextArg(int i)
{
	Applet* app = CAppContainer::getInstance()->app;
	if (this->numTextArgs + 1 >= 50) {
		app->Error("Added too many String Args");
	}
	this->dynamicArgs->append(i);
	this->argIndex[this->numTextArgs++] = (int16_t)this->dynamicArgs->length();
}

void Localization::addTextArg(Text *text, int i, int i2) {
	Applet* app = CAppContainer::getInstance()->app;
	if (this->numTextArgs + 1 >= 50) {
		app->Error("Added too many String Args");
	}
	text->substring(this->dynamicArgs, i, i2 - i);
	this->argIndex[this->numTextArgs++] = (int16_t)this->dynamicArgs->length();
}

void Localization::addTextArg(Text* text) {
	Applet* app = CAppContainer::getInstance()->app;
	if (this->numTextArgs + 1 >= 50) {
		app->Error("Added too many String Args");
	}
	this->dynamicArgs->append(text);
	this->argIndex[this->numTextArgs++] = (int16_t)this->dynamicArgs->length();
}

void Localization::addTextIDArg(int16_t i) {
	this->addTextArg((int16_t)(i >> 10 & 0x1F), (int16_t)(i & 0x3FF));
}

void Localization::addTextArg(int16_t i, int16_t i2) {
	Text *text = Localization::getLargeBuffer();

	this->composeText(i, i2, text);
	this->addTextArg(text);
	text->dispose();
}

void Localization::composeText(int i, Text *text) {
	this->composeText((int16_t)(i >> 10 & 0x1F), (int16_t)(i & 0x3FF), text);
}

void Localization::composeText(int16_t n, int16_t n2, Text *text) {
	char *textBuff = this->text[n];
	Applet* app = CAppContainer::getInstance()->app;

	if (textBuff == nullptr) {
		app->Error(85); // ERR_LOCALIZE_UNLOADED_TYPE
	}
	if (n2 < 0 || n2 > this->textCount[n]) {

		app->Error(84); // ERR_LOCALIZE_INVALID_STRING
	}
	
	int16_t n3 = this->textMap[n][n2];
	for (int i = textBuff[n3] & 0xFF; i != 0; i = (textBuff[n3] & 0xFF)) {

		if (i == '\\') {
			++n3;

			char c = textBuff[n3];
			if (c == '%') {
				text->append(c);
			}
			else if (c == 'n') {
				text->append('\n');
			}
			else {
				text->append('\\');
				text->append(c);
			}
		}
		else if (i == '%') {
			int n6 = (((textBuff[n3 + 1] - '0') * 10) + (textBuff[n3 + 2] - '0')) - 1;
			n3 += 2;

			//text->appendTextArg(n6);
			int _n2 = 0;
			int _n3 = (int)this->argIndex[n6];
			if (n6 > 0) {
				_n2 = (int)this->argIndex[n6 - 1];
			}
			this->dynamicArgs->substring(text, _n2, _n3 - _n2);
		}
		else {
			text->append((char)i);
		}
		++n3;
	}

	text->trim(); // iOS only
}

void Localization::composeTextField(int i, Text *text) {
	this->composeText((int16_t)(i >> 10), (int16_t)(i & 0x3FF), text);
}

bool Localization::isEmptyString(int16_t i, int16_t i2) {
	return ((this->text[i][this->textMap[i][i2]] & 0xFF) == 0) ? true: false;
}

bool Localization::isEmptyString(int i) {
	return this->isEmptyString((int16_t)(i >> 10), (int16_t)(i & 0x3FF));
}

void Localization::getCharIndices(char32_t c, int* i, int* i2)
{
	// [LOC] Cyrillic: the cells 144 to 211 the translation adds to the fonts (JavaStream.cpp): 32 capitals,
	// 32 small letters, Yo, yo
	int cell = -1;
	if (c >= U'\u0410' && c <= U'\u044F') {
		cell = 144 + (int)(c - U'\u0410');
	}
	else if (c == U'\u0401') {
		cell = 208;
	}
	else if (c == U'\u0451') {
		cell = 209;
	}
	else if (c == U'\u00AB' && Localization::cyrillicText) {
		cell = 210;	// (the Latin languages' guillemets keep the IPA's own)
	}
	else if (c == U'\u00BB' && Localization::cyrillicText) {
		cell = 211;
	}
	if (cell >= 0) {
		*i = cell;
		*i2 = 0;
		return;
	}

	uint8_t chr = c <= 0xff ? (uint8_t)c : '?';

	int index1 = chr - '!';
	int index2 = 0;

	switch (chr) {
	case 0x85:
		index1 = 94;
		break;
	case 0x8b:
		index1 = 101;
		break;
	case 0x8c:
		index1 = 142;
		break;
	case 0x8d:
		index1 = 100;
		break;
	case 0x99:
		index1 = 107;
		break;
	case 0x9c:
		index1 = 143;
		break;
	case 0xa1:
		index1 = 120;
		break;
	case 0xa2:
		index1 = 127;
		break;
	case 0xa9:
		index1 = 106;
		break;
	case 0xbc:
	case 0xbd:
	case 0xbe:
		index1 = 108 + (chr - 0xbc);
		break;
	case 0xbf:
		index1 = 119;
		break;
	case 0xc0:
	case 0xc1:
	case 0xc2:
	case 0xc3:
	case 0xc4:
	case 0xc5:
		index2 = 121 + (chr - 0xc0);
		index1 = 128;
		break;
	case 0xc8:
	case 0xc9:
	case 0xca:
	case 0xcb:
		index2 = 121 + (chr - 0xc8);
		if (chr == 0xcb) {
			++index2;
		}
		index1 = 129;
		break;
	case 0xcc:
	case 0xcd:
	case 0xce:
	case 0xcf:
		index2 = 121 + (chr - 0xcc);
		if (chr == 0xcf) {
			++index2;
		}
		index1 = 130;
		break;
	case 0xd1:
		index1 = 134;
		index2 = 122;
		break;
	case 0xd2:
	case 0xd3:
	case 0xd4:
	case 0xd5:
	case 0xd6:
		index2 = 121 + (chr - 0xd2);
		index1 = 131;
		break;
	case 0xd8:
		index1 = 46;
		index2 = 14;
		break;
	case 0xd9:
	case 0xda:
	case 0xdb:
	case 0xdc:
		index2 = 121 + (chr - 0xd9);
		if (chr == 0xdc) {
			++index2;
		}
		index1 = 132;
		break;
	case 0xdd:
		index1 = 133;
		index2 = 122;
		break;
	case 0xdf:
		index1 = 117;
		break;
	case 0xe0:
	case 0xe1:
	case 0xe2:
	case 0xe3:
	case 0xe4:
	case 0xe5:
		index2 = 121 + (chr - 0xe0);
		index1 = 135;
		break;
	case 0xe7:
		index1 = 116;
		break;
	case 0xe8:
	case 0xe9:
	case 0xea:
	case 0xeb:
		index2 = 121 + (chr - 0xe8);
		if (chr == 0xeb) {
			++index2;
		}
		index1 = 136;
		break;
	case 0xec:
	case 0xed:
	case 0xee:
	case 0xef:
		index2 = 121 + (chr - 0xec);
		if (chr == 0xef) {
			++index2;
		}
		index1 = 137;
		break;
	case 0xf0:
		index1 = 118;
		break;
	case 0xf1:
		index1 = 140;
		index2 = 124;
		break;
	case 0xf2:
	case 0xf3:
	case 0xf4:
	case 0xf5:
	case 0xf6:
		index2 = 121 + (chr - 0xf2);
		index1 = 138;
		break;
	case 0xf9:
	case 0xfa:
	case 0xfb:
	case 0xfc:
		index2 = 121 + (chr - 0xf9);
		if (chr == 0xfc) {
			++index2;
		}
		index1 = 139;
		break;
	case 0xfd:
		index1 = 141;
		index2 = 122;
		break;
	case 0xff:
		index1 = 141;
		index2 = 125;
		break;
	}

	*i = index1;
	*i2 = index2;
}

// --------------------
// Text Class
// --------------------

Text::Text(int countChars) {
	//printf("Text::init\n");

	this->chars = new char32_t [countChars];
    std::fill_n(this->chars, countChars, char32_t(0));
    this->_length = 0;
	this->chars[0] = '\0';
	this->stringWidth = -1;
}

Text::~Text() {
}

static bool isValidChar(char32_t ch) {
    if (ch == U'\0') return false;

    // За пределами допустимого диапазона Unicode
    if (ch > 0x10FFFF) return false;

    // Суррогаты недопустимы в UTF-32
    if (ch >= 0xD800 && ch <= 0xDFFF) return false;

    // Основные управляющие символы
    if (ch < 0x20) return false;  // C0 control codes
    if (ch >= 0x7F && ch < 0xA0) return false; // DEL и C1 control codes

    return true;
}

static const char* char32_to_utf8(const char32_t* wide_str, int length) {
    static thread_local std::string buffer;
    buffer.clear();
    buffer.reserve(length * 4); // Максимум 4 байта на символ в UTF-8
    std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t> converter;

    for (int i = 0; i < length; i++) {
        try {
            if (isValidChar(wide_str[i])) {
                buffer.append(converter.to_bytes(wide_str[i]));
            }
        }
        catch (...) {
            // Игнорируем ошибки конвертации
        }
    }
    return buffer.c_str();
}

void Text::char_to_char32(const char* utf8_str) {
    if (!utf8_str) return;

    try {
        std::wstring_convert<std::codecvt_utf8<char32_t>, char32_t> converter;
        std::u32string wide_str = converter.from_bytes(utf8_str);
        auto array = wide_str.c_str();
        _length = wide_str.length(); // или wide_str.size()
        std::copy(array, array + _length, chars);
        chars[_length] = U'\0';
    }
    catch (...) {
        _length = 0;
    }
}


bool Text::containsValidChars() {
    for (int i = 0; i<_length; i++) {
        if (isValidChar(chars[i])){
            return true;
        }
    }

    return false;
}

void Text::translateText() {
    // (the translator takes English: the other languages, Russian among them, are shown as they are)
    Localization* loc = CAppContainer::getInstance()->app->localization;
    bool needToTranslateText = !isTranslated && loc->enableMachineTextTranslation
                               && loc->defaultLanguage == Languages::ENGLISH && containsValidChars();
    if (!needToTranslateText){
        return;
    }

    auto charsArray = char32_to_utf8(chars, _length);

    if (!charsArray || strlen(charsArray) == 0){
        return;
    }

    auto translatedCharsArray = translate(charsArray, false);

    isTranslated = strcmp(charsArray, translatedCharsArray) != 0;

    if (isTranslated){
        char_to_char32(translatedCharsArray);
    }
}

bool Text::startup() {
	//printf("Text::startup\n");

	return false;
}

int Text::length() {
    return this->_length;
}

void Text::setLength(int i) {
	if (i < 0) {
		i = 0;
	}
    this->_length = i;
    this->chars[i] = '\0';
    isTranslated = false;
}

Text* Text::deleteAt(int i, int i2) {
    size_t move_start = i + i2;
    size_t move_count = this->_length - move_start;

    if (move_count > 0) {
        std::copy(
                this->chars + move_start,
                this->chars + move_start + move_count,
                this->chars + i
        );
    }
    this->_length -= i2;
	this->chars[this->_length] = '\0';
	return this;
}

char32_t Text::charAt(int i) {
    return this->chars[i];
}

void Text::setCharAt(char c, int i) {
	this->chars[i] = Localization::toChar32(c);
}

Text* Text::append(char c) {
	this->chars[this->_length++] = Localization::toChar32(c);
	this->chars[this->_length] = '\0';
	return this;
}

Text* Text::append(uint8_t c) {
	this->chars[this->_length++] = Localization::toChar32((char)c);
	this->chars[this->_length] = '\0';
	return this;
}

Text* Text::append(char* c) {
	int i, len;
	len = strlen(c);
	for (i = 0; i < len; i++) {
		this->chars[this->_length++] = Localization::toChar32(c[i]);
	}
	this->chars[this->_length] = '\0';
	return this;
}

Text* Text::append(int i) {
	return this->insert(i, this->_length);
}

Text* Text::append(Text* t) {
	return this->append(t, 0, t->_length);
}

Text* Text::append(Text* t, int i) {
	return this->append(t, i, t->_length - i);
}

Text* Text::append(Text* t, int i, int i2) {
	if (i2 > 0) {
        std::copy(
                t->chars + i,         // Начало источника
                t->chars + i + i2,    // Конец источника (последний элемент + 1)
                this->chars + this->_length // Начало назначения
        );

        this->_length += i2;
		this->chars[this->_length] = '\0';
	}
	return this;
}

Text* Text::insert(char c, int i) {
    size_t shift_count = this->_length - i;
    std::copy_backward(
            this->chars + i,            // Начало источника
            this->chars + i + shift_count, // Конец источника
            this->chars + i + 1 + shift_count // Конец целевой области
    );
    this->chars[i] = Localization::toChar32((char)c);
	this->chars[++this->_length] = '\0';
	return this;
}

Text* Text::insert(uint8_t c, int i) {
    size_t shift_count = this->_length - i;
    std::copy_backward(
            this->chars + i,
            this->chars + i + shift_count,
            this->chars + i + 1 + shift_count
    );
    this->chars[i] = Localization::toChar32((char)c);
	this->chars[++this->_length] = '\0';
	return this;
}

Text* Text::insert(int i, int i2) {
	if (i < 0) {
		this->insert('-', i2);
		++i2;
		i = -i;
	}
	do {
		this->insert((char)('0' + i % 10), i2);
		i /= 10;
	} while (i != 0);
	return this;
}

Text* Text::insert(char* c, int i) {
	return this->insert(c, 0, strlen(c), i);
}

Text* Text::insert(char* c, int i, int i2, int i3) {
    std::copy_backward(this->chars + i3,                    // откуда начинаем
                       this->chars + this->_length,         // до куда копируем
                       this->chars + this->_length + i2);   // конец назначения

    this->_length += i2;
	while (--i2 >= 0) {
		this->chars[i3++] = Localization::toChar32(c[i++]);
	}
	this->chars[this->_length] = '\0';
	return this;
}

int Text::findFirstOf(char c) {
	int i = 0;
	while (i < this->_length) {
		if (this->chars[i] == Localization::toChar32(c)) {
			return i;
		}
		++i;
	}
	return -1;
}

int Text::findFirstOf(char c, int i) {
	while (i < this->_length) {
		if (this->chars[i] == Localization::toChar32(c)) {
			return i;
		}
		++i;
	}
	return -1;
}

int Text::findAnyFirstOf(char* c, int i) {
	while (i < this->_length) {
		for (int j = 0; c[j] != '\0'; ++j) {
			if (this->chars[i] == Localization::toChar32(c[j])) {
				return i;
			}
		}
		++i;
	}
	return -1;
}

int Text::findLastOf(char c) {
	int i = this->_length;
	while (--i >= 0) {
		if (this->chars[i] == Localization::toChar32(c)) {
			return i;
		}
	}
	return -1;
}

int Text::findLastOf(char c, int n) {
	while (--n >= 0) {
		if (this->chars[n] == Localization::toChar32(c)) {
			return n;
		}
	}
	return -1;
}

void Text::substring(Text* t, int i) {
	for (int j = i; j < this->_length; j++) {
		t->chars[t->_length++] = this->chars[j];
	}
}

void Text::substring(Text* t, int i, int i2) {
	for (int j = i; j < (i + i2); j++) {
		t->chars[t->_length++] = this->chars[j];
	}
}

void Text::dehyphenate() {
	this->dehyphenate(0, this->_length);
}

void Text::dehyphenate(int i, int i2) {
	int first;
	while ((first = this->findFirstOf('-', i)) != -1 && first < i + i2) {
		this->deleteAt(first, 1);
		i2 -= first - i + 2;
		i = ++first;
	}
}

void Text::trim() {
	this->trim(true, true);
}

void Text::trim(bool b, bool b2) {
	if (b) {
		while (this->_length > 0 && this->chars[0] == ' ') {
			this->deleteAt(0, 1);
		}
	}
	if (b2) {
		while (this->_length > 0 && this->chars[this->_length - 1] == ' ') {
			this->deleteAt(this->_length - 1, 1);
		}
	}
}

int Text::wrapText(int i) {
	return this->wrapText(0, i, -1, '|');
}

int Text::wrapText(int i, char c) {
	return this->wrapText(0, i, -1, c);
}

int Text::wrapText(int i, int i2, char c) {
	return this->wrapText(0, i, i2, c);
}

int Text::wrapText(int i, int i2, int i3, char c) {
	char wordBreaks[5];
	char32_t n8;
    char32_t * chars;
	bool n9;
	int length, n4, n5, n6, n7, n10, n11, n12;

	memcpy(wordBreaks, "|\n- ", 5);

	length = this->_length;
	chars = this->chars;
	n4 = 0;
	n5 = 0;
	n6 = 0;
	n7 = i;
	n8 = '\0';
	n9 = false;
	while ((n12 = this->findAnyFirstOf(wordBreaks, i)) != -1) {
		n5 += n12 - i;
		if (n9 == false && n8 == '-') {
			--n5;
		}
		if (n5 + ((chars[n12] == '-') ? 1 : 0) > i2 || n8 == '|' || n8 == '\n') {
			n4 += i - n7;
			if (n9 != false) {
				--i;
			}
			n7 = this->insertLineBreak(n7, i - 1, c);
			i = n7 + 1;
			++n6;
			/*while (i < this->_length && n6 < i3 && (chars[i - 1] == '|' || chars[n - 1] == '\n')) {
				++n6;
				++n;
				++n7;
			}*/
			n5 = 1;
			n8 = 0;
			n9 = false;
			if (i3 > 0 && n6 == i3) {
				this->_length = n7;
				return n4;
			}
		}
		else {
			n9 = false;
			n8 = chars[n12];
			i = n12 + 1;
			++n5;
			if (n8 == '-' && chars[i] == '-') {
				n9 = true;
				++i;
			}
		}
	}
	n10 = n5 + (this->_length - i);
	if (n9 == false && n8 == '-') {
		--n10;
	}
	if (n10 > i2 || n8 == '|' || n8 == '\n') {
		n11 = n4 + (i - n7);
		if (n9 != false) {
			--i;
		}
		n7 = this->insertLineBreak(n7, i - 1, c);
		i = n7 + 1;
		++n6;
		if (i3 > 0 && n6 == i3) {
			this->_length = n7;
			return n11;
		}
	}
	this->stringWidth = this->_length - n7;
	this->dehyphenate(n7, this->_length - n7);
	return length;
}

int Text::insertLineBreak(int i, int i2, char c) {
	if (this->chars[i2] == '-') {
		++i2;
		if (this->chars[i2] == '-') {
			this->chars[i2] = c;
		}
		else {
			this->insert(c, i2);
		}
	}
	else {
		this->chars[i2] = c;
	}
	int oldlen = this->_length;
	this->dehyphenate(i, i2 - i - 1);
	return (i2 - (oldlen - this->_length)) + 1;
}

int Text::getStringWidth() {
	return this->getStringWidth(0, this->length(), true);
}

int Text::getStringWidth(bool b) {
	return this->getStringWidth(0, this->length(), b);
}

int Text::getStringWidth(int i, int i2, bool b) {
	Applet* app = CAppContainer::getInstance()->app;
    bool useSDLTTFRendering = app->localization->enableSDLTTF && !app->warFontActive();
	int n2 = 0;
	int n3 = 0;
	if (i2 == -1 || i2 >= this->length()) {
		i2 = this->length();
	}
	if (i >= 0 && i < i2) {
		for (int j = i; j < i2; ++j) {
			auto c = this->charAt(j);
            bool useSDLTTFRenderingForChar = useSDLTTFRendering && isValidChar(c);
            auto charWidth = useSDLTTFRenderingForChar ? Applet::TTF_CHAR_SPACING : Applet::CHAR_SPACING[app->fontType];
			if (c == '\n' || c == '|') {
				if (!b) {
					break;
				}
				if (n3 > n2) {
					n2 = n3;
					n3 = 0;
				}
			}
			else if (c == ' ') {
				n3 += charWidth;
			}
			else if (c == '^' && j != i2 - 1) {
				int16_t n4 = (int16_t)(this->charAt(++j) - '0');
				if (n4 < 0 || n4 > 9) {
					n3 += charWidth;
					--j;
				}
			}
			else {
				n3 += charWidth;
			}
		}
	}
	if (n3 > n2) {
		n2 = n3;
	}
	return n2;
}

int Text::getNumLines() {
	int numLines = 1;
	for (int i = 0; i < this->length(); ++i) {
		auto c = this->charAt(i);
		if (c == '\n' || c == '|') {
			++numLines;
		}
	}
	return numLines;
}

bool Text::compareTo(Text* t) {
	bool b = t->_length == this->_length;
	for (int i = 0; b && i < this->_length; i++) {
		b = (t->chars[i] == this->chars[i]) ? true : false;
	}
	return b;
}

bool Text::compareTo(char *str) {
	bool b = strlen(str) == this->_length;
	for (int i = 0; b && i < this->_length; i++) {
		b = (Localization::toChar32(str[i]) == this->chars[i]) ? true : false;
	}
	return b;
}

void Text::toLower() {
	for (int i = 0; i < this->_length; ++i) {
		this->chars[i] = Localization::toLower(this->chars[i]);
	}
}

void Text::toUpper() {
	for (int i = 0; i < this->_length; ++i) {
		this->chars[i] = Localization::toUpper(this->chars[i]);
	}
}

void Text::dispose() {
	Applet* app = CAppContainer::getInstance()->app;
	Localization* loc = app->localization;

	for (int i = 0; i < 7; ++i) {
		if (loc->scratchBuffers[i] == this) {
			loc->bufferFlags &= ~(bit32(i));
			this->setLength(0);
			return;
		}
	}
}

bool Localization::loadRussianData() {
	this->ruDataLoaded = false;
	if (RU_DATA_SIZE < 6) {
		return false;
	}
	if (memcmp(RU_DATA, "WRU1", 4) != 0) {
		return false;
	}
	int tableCount = (int)RU_DATA[4] | ((int)RU_DATA[5] << 8);
	if (tableCount != Strings::FILE_MAX) {
		return false;
	}

	uint32_t offset = 6;
	for (int i = 0; i < (Strings::FILE_MAX); ++i) {
		if (offset + 6 > RU_DATA_SIZE) {
			return false;
		}
		int count = (int)RU_DATA[offset] | ((int)RU_DATA[offset + 1] << 8);
		uint32_t size = (uint32_t)RU_DATA[offset + 2] |
			((uint32_t)RU_DATA[offset + 3] << 8) |
			((uint32_t)RU_DATA[offset + 4] << 16) |
			((uint32_t)RU_DATA[offset + 5] << 24);
		offset += 6;
		if (offset + size > RU_DATA_SIZE) {
			return false;
		}
		this->ruTextCount[i] = count;
		this->ruTextSize[i] = (int)size;
		this->ruTablePtr[i] = RU_DATA + offset;
		offset += size;
	}

	this->ruDataLoaded = true;
	return true;
}

void Localization::loadRussianTable(int index) {
	if (!this->ruDataLoaded || index < 0 || index >= (Strings::FILE_MAX) || this->text[index] == nullptr) {
		return;
	}

	int size = this->ruTextSize[index];
	if (size > this->textSizes[index]) {
		size = this->textSizes[index];
	}
	if (size <= 0) {
		return;
	}

	memcpy(this->text[index], this->ruTablePtr[index], size);
	this->text[index][size] = 0;

	uint16_t* textMap = this->textMap[index];
	char* text = this->text[index];
	int j = 0;
	textMap[j++] = 0;
	for (int i = 0; i < size; ++i) {
		if (text[i] == 0) {
			if (j >= this->textCount[index] + 2) {
				break;
			}
			textMap[j++] = (uint16_t)(i + 1);
		}
	}
}

