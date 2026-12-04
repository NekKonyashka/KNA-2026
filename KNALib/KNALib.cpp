// Статическая библиотека языка KNA-2026 (спецификация, п. 1.18 и 7.3): функции power и extent, а также
// функции ввода и вывода для операторов project и capture и служебные функции, которые вызывает сгенерированный
// код. Сборка: проект "Статическая библиотека (.lib)", платформа Win32 (x86).
// Все функции экспортируются без декорирования C++ (extern "C") и используют соглашение stdcall:
// в объектном коде их имена имеют вид _имя@размер_параметров, как ожидает MASM.
#include <windows.h>
#include "KNALib.h"

namespace {
	bool inited = false;
	const int LINE_MAX_SIZE = 256;

	void Init() {                                        // строки в программе хранятся в кодировке Windows-1251
		if (!inited) {
			SetConsoleCP(1251);
			SetConsoleOutputCP(1251);
			inited = true;
		}
	}

	int Len(const char* s) {
		int n = 0;
		while (s[n] != '\0') {
			n++;
		}
		return n;
	}

	void Write(HANDLE h, const char* s, int len) {
		DWORD written;
		WriteFile(h, s, len, &written, NULL);
	}

	void WriteLine(HANDLE h, const char* s) {
		Write(h, s, Len(s));
		Write(h, "\r\n", 2);
	}

	// Чтение строки со стандартного ввода: в buf попадают первые max символов, остальные отбрасываются;
	// символы \r и \n в результат не входят.
	void ReadLine(char* buf, int max) {
		HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
		int n = 0;
		char c;
		DWORD got;
		while (ReadFile(in, &c, 1, &got, NULL) && got == 1 && c != '\n') {
			if (c != '\r' && n < max) {
				buf[n++] = c;
			}
		}
		buf[n] = '\0';
	}
}

extern "C" void __stdcall rterror(int code);

// Целая степень: основание в степени показатель. При переполнении результат берётся по модулю 2^32.
// Отрицательный показатель: значение вычисляется как дробь 1/основание^|показатель|, дробная часть отбрасывается
// (результат: 1 или -1 для основания 1 или -1, иначе 0). Нулевое основание с отрицательным показателем - деление
// на ноль (ошибка времени выполнения 900).
extern "C" int __stdcall power(int base, int exp) {
	if (exp < 0) {
		if (base == 0) {
			rterror(900);
		}
		if (base == 1) {
			return 1;
		}
		if (base == -1) {
			return (exp % 2 == 0) ? 1 : -1;
		}
		return 0;
	}
	unsigned int result = 1;
	unsigned int b = (unsigned int)base;
	unsigned int e = (unsigned int)exp;
	while (e > 0) {
		if (e & 1) {
			result *= b;
		}
		b *= b;
		e >>= 1;
	}
	return (int)result;
}

// Длина строки без завершающего нулевого байта.
extern "C" int __stdcall extent(const char* s) {
	return Len(s);
}

// Оператор project для числа: десятичная запись и переход на новую строку.
extern "C" void __stdcall outnum(int value) {
	Init();
	char buf[16];
	int pos = 15;
	buf[pos] = '\0';
	unsigned int u = value < 0 ? 0u - (unsigned int)value : (unsigned int)value;
	do {
		buf[--pos] = (char)('0' + u % 10);
		u /= 10;
	} while (u > 0);
	if (value < 0) {
		buf[--pos] = '-';
	}
	WriteLine(GetStdHandle(STD_OUTPUT_HANDLE), buf + pos);
}

// Оператор project для строки: символы строки и переход на новую строку.
extern "C" void __stdcall outtxt(const char* s) {
	Init();
	WriteLine(GetStdHandle(STD_OUTPUT_HANDLE), s);
}

// Оператор capture для числа: читается строка, число записывается в десятичной системе (допустим знак).
// Некорректная запись даёт 0. Переполнение не контролируется: значение берётся по модулю 2^32 (для smallnumber
// сгенерированный код сохраняет младшие 16 разрядов, то есть значение по модулю 2^16).
extern "C" int __stdcall inpnum() {
	Init();
	char buf[LINE_MAX_SIZE];
	ReadLine(buf, LINE_MAX_SIZE - 1);
	int i = 0;
	while (buf[i] == ' ' || buf[i] == '\t') {
		i++;
	}
	bool negative = false;
	if (buf[i] == '-' || buf[i] == '+') {
		negative = buf[i] == '-';
		i++;
	}
	int first = i;
	unsigned int u = 0;
	while (buf[i] >= '0' && buf[i] <= '9') {
		u = u * 10 + (unsigned int)(buf[i] - '0');
		i++;
	}
	while (buf[i] == ' ' || buf[i] == '\t') {
		i++;
	}
	if (i == first || buf[i] != '\0') {
		return 0;
	}
	return (int)(negative ? 0u - u : u);
}

// Оператор capture для строки: до нажатия Enter, не более 255 символов, лишние отбрасываются.
extern "C" void __stdcall inptxt(char* buf) {
	Init();
	ReadLine(buf, 255);
}

// Копирование строки вместе с завершающим нулевым байтом (присваивание text, передача параметров text).
extern "C" void __stdcall copytxt(char* dst, const char* src) {
	int i = 0;
	while ((dst[i] = src[i]) != '\0') {
		i++;
	}
}

// Ошибка времени выполнения: сообщение и завершение программы с кодом ошибки.
extern "C" void __stdcall rterror(int code) {
	Init();
	HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
	if (code == 900) {
		WriteLine(h, "\xCE\xF8\xE8\xE1\xEA\xE0 900: \xC4\xE5\xEB\xE5\xED\xE8\xE5 \xED\xE0 \xED\xEE\xEB\xFC");     // Ошибка 900: Деление на ноль
	}
	else {
		WriteLine(h, "Runtime error");
	}
	ExitProcess((UINT)code);
}
