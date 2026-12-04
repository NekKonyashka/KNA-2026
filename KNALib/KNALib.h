#pragma once
namespace {

	void Init();

	int Len(const char* s);

	void Write(HANDLE h, const char* s, int len);

	void WriteLine(HANDLE h, const char* s);

	void ReadLine(char* buf, int max);
}

extern "C" void __stdcall rterror(int code);

extern "C" int __stdcall power(int base, int exp);

extern "C" int __stdcall extent(const char* s);

extern "C" void __stdcall outnum(int value);

extern "C" void __stdcall outtxt(const char* s);

extern "C" int __stdcall inpnum();

extern "C" void __stdcall inptxt(char* buf);

extern "C" void __stdcall copytxt(char* dst, const char* src);
