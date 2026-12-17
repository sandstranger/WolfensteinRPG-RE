#ifndef __TEXT_H__
#define __TEXT_H__

#include <stdint.h>
#include "MenuStrings.h"
#include "Translator.h"

class Text;
class InputStream;

// -------------------
// Localization Class
// -------------------

class Localization
{
private:

public:
	static constexpr int MAXBUFFERS = 7;
	static constexpr int MAX_STRING_ARGS = 50;
	static constexpr uint8_t HYPHEN = '-';

	static constexpr char* STRINGS_MENUS[4][49] = {
		{ // INGLES
		"Options", "Language", "Sound", "Video", "Input",
		"Sound", "SFX Volume:", "Music Volume:",
		"Video", "Window Mode:", "Windowed", "Borderless", "FullScreen", "VSync:", "Resolution:", "TinyGL:", "Apply Changes",
		"Input", "Touch Controls", "Bindings", "Controller",
		"Touch Controls", "Button Transparency:",
		"Bindings", "Unbound",
		"MOVEMENT",
		"Move Forward", "Move Backward", "Move Left", "Move Right", "Turn Left", "Turn Right",
		"OTHER",
		"Atk/Talk/Use", "Next Weapon", "Prev Weapon", "Pass Turn", "Automap", "Menu", "Items/Info", "Syringes", "Journal", "Reset Binds", " ",
		"Controller", "Vibration", "Vibration Intensity", "Deadzone", "Control layout:"
		},
		{ // FRANCES Appuyez sur une nouvelle touche pour
		"Options", "Langue", "Son", "Vid\351o", "Commandes",
		"Son", "Volume effets :", "Volume musique :",
		"Vid\351o", "Mod.Affichage :", "Fen\352tr\351", "Sans Bords", "Plein \311cran", "VSync :", "R\351solution :", "TinyGL :", "Valider Les Modifications",
		"Commandes", "Contr\364les Tactiles", "Assignation Commandes", "Manette",
		"Contr\364les Tactiles", "Transparence touches",
		"Assignation Commandes", "Non Assgn\351e",
		"MOUVEMENT",
		"Avant", "Arri\350re", "D\351pl.Gauche", "D\351pl.Droit", "Tourner Gauche", "Tourner Droit",
		"AUTRE",
		"Att/Parl/Util", "Arme Suivante", "Arme Pr\351c\351dente", "Pass.Tour", "Carte", "Menu", "Articles/Info", "Seringues", "Journal", "R\351initialiser Les Commandes", " ",
		"Manette", "Vibration", "Intensit\351 de Vibration", "Zone Morte", "Config. Contr\364les"
		},
		{ // ITALIANO Premi un nuovo tasto per
		"Opzioni", "Lingua", "Audio", "Video", "Comandi",
		"Audio", "Volume Effettii:", "Volume Musica:",
		"Video", "Mod.Finestra:", "Finestra", "Senza Bordi", "Sch. Intero", "VSync:", "Risoluzione:", "TinyGL:", "Applica Modifiche",
		"Comandi", "Controlli Touch", "Assegnazione Comandi", "Controller",
		"Controlli Touch", "Trasparenza Tasti",
		"Assegnazione Comandi", "Non Assegnato",
		"MOVIMENTO",
		"Avanti", "Indietro", "Sposta Sinistra", "Sposta Destra", "Ruota Sinistra", "Ruota Destra",
		"ALTRO",
		"Att/Parl/Usa", "Arma Successiva", "Arma Precedente", "Pass.Turno", "Automappa", "Menu", "Oggetti/Info", "Siringhe", "Diario", "Ripristina Assegnazioni", " ",
		"Controller", "Vibrazione", "Intensit\340 Vibrazione", "Zona Morta", "Schema controlli"
		},
		{ // ESPA�OL Presiona una nueva tecla para
		"Opciones", "Idioma", "Sonido", "V\355deo", "Entrada",
		"Sonido", "Vol.Efectos:", "Vol.M\372sica:",
		"V\355deo", "Modo Ventana:", "En Ventana", "Sin Bordes", "Pant.Completa", "VSync:", "Resoluci\363n:", "TinyGL:", "Aplicar Cambios",
		"Entrada", "Controles T\341ctiles", "Asignaciones", "Mando",
		"Controles T\341ctiles", "Transparencia de Botones:",
		"Asignaciones", "Sin vincular",
		"MOVIMIENTO",
		"Adelante", "Atras", "Mover Izquierda", "Mover Derecha", "Girar Izquierda", "Girar Derecha",
		"OTROS",
		"Atq/Habl/Usar", "Arma Siguiente", "Arma Anterior", "Pasar Turno", "Automapa", "Men\372", "Art\355culos/Info", "Jeringas", "Diario", "Restablecer Asignaciones", " ",
		"Mando", "Vibraci\363n", "Intensidad de Vibraci\363n", "Zona Muerta", "Dise\361o de Control:"
		}
	};

    bool enableSDLTTF;
    bool enableMachineTextTranslation;
    Text* scratchBuffers[Localization::MAXBUFFERS];
	int bufferFlags;
	Text* dynamicArgs;
	int16_t argIndex[Localization::MAX_STRING_ARGS];
	int numTextArgs;
	bool selectLanguage;
	int defaultLanguage;
	int textSizes[Strings::FILE_MAX];
	int textCount[Strings::FILE_MAX];
	char** text;
	uint16_t** textMap;
	int* textIndex;
	int textLastType;
	int textCurChunk;
	int textCurOffset;
	InputStream* textChunkStream;

	// Embedded Russian localization data.
	bool ruDataLoaded;
	int ruTextCount[Strings::FILE_MAX];
	int ruTextSize[Strings::FILE_MAX];
	const uint8_t* ruTablePtr[Strings::FILE_MAX];

	// Constructor
	Localization();
	// Destructor
	~Localization();

	bool startup();
	static bool isSpace(char32_t c);
	static bool isDigit(char32_t c);
	static char32_t toLower(char32_t c);
	static char32_t toUpper(char32_t c);
	// [LOC] Bytes become Unicode as they enter a Text: the Russian strings are Windows-1251, the others Latin-1 (the
	// byte is the code point), so it goes by the language of the strings being composed (cyrillicText)
	static bool cyrillicText;
	static char32_t toChar32(char c);
	struct CyrillicTextScope {	// (the language menu composes every language's own name)
		bool previous;
		explicit CyrillicTextScope(bool cyrillic) : previous(cyrillicText) { cyrillicText = cyrillic; }
		~CyrillicTextScope() { cyrillicText = previous; }
	};
	bool hasLanguage(int language) const;
	Text* getSmallBuffer();
	Text* getFatalErrorBuffer();
	Text* getLargeBuffer();
	void freeAllBuffers();
	void allocateText(int index);
	void unloadText(int index);
	void setLanguage(int language);
	void beginTextLoading();
	void finishTextLoading();
	void loadTextFromIndex(int i, int textLastType);
	void loadText(int index);
	bool loadRussianData();
	void loadRussianTable(int index);
	void resetTextArgs();
	void addTextArg(char c);
	void addTextArg(int i);
	void addTextArg(Text* text, int i, int i2);
	void addTextArg(Text* text);
	void addTextIDArg(int16_t i);
	void addTextArg(int16_t i, int16_t i2);
	static constexpr int STRINGID(int16_t i, int16_t i2) {
		return i << 10 | i2;
	};
	void composeText(int i, Text* text);
	void composeText(int16_t n, int16_t n2, Text* text);
	void composeTextField(int i, Text* text);
	bool isEmptyString(int16_t i, int16_t i2);
	bool isEmptyString(int i);
	void getCharIndices(char32_t c, int* i, int* i2);
};

// -----------
// Text Class
// -----------

class Text
{
private:
    bool containsValidChars();
    void char_to_char32(const char* utf8_str);
public:
    bool isTranslated;
    char32_t *chars;
	int _length;
	int stringWidth;

	// Constructor
	Text(int countChars);
	// Destructor
	~Text();

	bool startup();
	int length();
    void translateText();
    void setLength(int i);
	Text* deleteAt(int i, int i2);
    char32_t charAt(int i);
	void setCharAt(char c, int i);
	Text* append(char c);
	Text* append(uint8_t c);
	Text* append(char* c);
	Text* append(int i);
	Text* append(Text* t);
	Text* append(Text* t, int i);
	Text* append(Text* t, int i, int i2);
	Text* insert(char c, int i);
	Text* insert(uint8_t c, int i);
	Text* insert(int i, int i2);
	Text* insert(char* c, int i);
	Text* insert(char* c, int i, int i2, int i3);
	int findFirstOf(char c);
	int findFirstOf(char c, int i);
	int findLastOf(char c);
	int findLastOf(char c, int n);
	int findAnyFirstOf(char* c, int i);
	void substring(Text* t, int i);
	void substring(Text* t, int i, int i2);
	void dehyphenate();
	void dehyphenate(int i, int i2);
	void trim();
	void trim(bool b, bool b2);
	int wrapText(int i);
	int wrapText(int i, char c);
	int wrapText(int i, int i2, char c);
	int wrapText(int i, int i2, int i3, char c);
	int insertLineBreak(int i, int i2, char c);
	int getStringWidth();
	int getStringWidth(bool b);
	int getStringWidth(int i, int i2, bool b);
	int getNumLines();
	bool compareTo(Text* t);
	bool compareTo(char* str);
	void toLower();
	void toUpper();
	void dispose();
};

#endif