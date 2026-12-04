#include "Generator.h"
#include "Error.h"
#include <map>
#include <string>
#include <vector>

// Модель памяти (спецификация, п. 1.17): литералы text - в сегменте .const, переменные и параметры - в стековом
// кадре блока (number - 4 байта, smallnumber - 2 байта, text - буфер 256 байт). Значения выражений вычисляются
// на аппаратном стеке по обратной польской записи: значение number и smallnumber - 32-разрядное со знаком,
// значение text - адрес первого байта строки. Результат блока возвращается в EAX; для блока типа text вызывающий
// передаёт скрытый первый параметр - адрес буфера для результата. Соглашение о вызовах - stdcall (п. 1.22).

namespace GEN {
	struct Ctx {                          // данные одного блока
		std::map<int, int> varOff;        // индекс записи ТИ -> смещение от EBP
		std::map<int, int> callBuf;       // позиция '@' -> смещение буфера результата вызова блока типа text
		std::map<int, int> loopCnt;       // позиция repeat -> смещение скрытого числа повторений
		std::map<int, int> loopIter;      // позиция repeat -> смещение счётчика итераций
		int local;                        // занято байт локальных данных
		IT::IDDATATYPE ret;               // тип результата блока
		bool isMain;
		int paramBytes;                   // размер параметров в байтах (операнд команды ret)
		bool returned;                    // ret уже выдан
	};

	struct Loop {                         // открытый цикл repeat
		int label;
		int iter;
	};

	static std::ostream* out;
	static LT::LexTable* lt;
	static IT::IdTable* it;
	static int labels;
	static std::map<int, int> callStart;  // начало ПОЛИЗ вызова-оператора -> позиция его ';'

	static void Line(const std::string& s) {
		*out << "\t" << s << "\n";
	}

	static std::string Num(int n) {
		return std::to_string(n);
	}

	static std::string Mem(int off) {
		if (off < 0) {
			return "[ebp-" + Num(-off) + "]";
		}
		return "[ebp+" + Num(off) + "]";
	}

	static std::string Lab(int n) {
		return "L" + Num(n);
	}

	static std::string Mangle(const std::string& name) {      // имя блока -> метка ассемблера
		if (name == "main") {
			return name;
		}
		static const char* hex = "0123456789ABCDEF";
		std::string r = "fn_";
		for (size_t k = 0; k < name.size(); k++) {
			unsigned char c = (unsigned char)name[k];
			if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
				r += (char)c;
			}
			else {
				r += "_x";
				r += hex[c >> 4];
				r += hex[c & 15];
			}
		}
		return r;
	}

	static int FindSemi(int from) {
		int i = from;
		while (i < lt->size && lt->table[i].lexema != LEX_SEMICOLON) {
			i++;
		}
		return i;
	}

	static bool IsLibrary(IT::Entry& e) {                      // power и extent занесены в таблицу до разбора
		return e.idtype == IT::F && e.idxfirstLE < 0;
	}

	// ---------- заголовок и константы ----------

	static void Head() {
		*out << ".586P\n";
		*out << ".model flat, stdcall\n";
		*out << "option casemap:none\n";
		*out << "includelib kernel32.lib\n";
		*out << "includelib KNALib.lib\n";
		*out << "\n";
		*out << "ExitProcess PROTO :DWORD\n";
		*out << "power PROTO :DWORD, :DWORD\n";
		*out << "extent PROTO :DWORD\n";
		*out << "outnum PROTO :DWORD\n";
		*out << "outtxt PROTO :DWORD\n";
		*out << "inpnum PROTO\n";
		*out << "inptxt PROTO :DWORD\n";
		*out << "copytxt PROTO :DWORD, :DWORD\n";
		*out << "rterror PROTO :DWORD\n";
		*out << "\n";
		*out << ".stack 4096\n";
		*out << "\n";
	}

	static void Const() {
		*out << ".const\n";
		for (int k = 0; k < it->size; k++) {
			IT::Entry& e = it->table[k];
			if (e.idtype != IT::L || e.iddatatype != IT::TXT) {
				continue;
			}
			// Байты строки выводятся числами, кроме печатных ASCII-символов (без кавычки): так в исходном тексте на
			// ассемблере нет проблем с кавычками и кодировкой.
			std::vector<std::string> items;
			std::string run = "";
			for (int n = 0; n < e.value.vstr.len; n++) {
				unsigned char c = (unsigned char)e.value.vstr.str[n];
				if (c >= 32 && c < 127 && c != '"') {
					run += (char)c;
					if (run.size() >= 60) {
						items.push_back("\"" + run + "\"");
						run = "";
					}
				}
				else {
					if (!run.empty()) {
						items.push_back("\"" + run + "\"");
						run = "";
					}
					items.push_back(Num(c));
				}
			}
			if (!run.empty()) {
				items.push_back("\"" + run + "\"");
			}
			items.push_back("0");
			std::string lineText = "lit" + Num(k) + " BYTE ";
			int inLine = 0;
			for (size_t n = 0; n < items.size(); n++) {
				if (inLine == 8) {
					*out << lineText << "\n";
					lineText = "\tBYTE ";
					inLine = 0;
				}
				if (inLine > 0) {
					lineText += ", ";
				}
				lineText += items[n];
				inLine++;
			}
			*out << lineText << "\n";
		}
		*out << "\n";
	}

	// ---------- кадр блока ----------

	static int Alloc(Ctx& c, int size, int align) {
		c.local += size;
		while (c.local % align != 0) {
			c.local++;
		}
		return -c.local;
	}

	static void AddVar(Ctx& c, int idx) {
		if (c.varOff.find(idx) != c.varOff.end()) {
			return;
		}
		IT::IDDATATYPE t = it->table[idx].iddatatype;
		if (t == IT::TXT) {
			c.varOff[idx] = Alloc(c, TI_TEXT_MAXSIZE + 1, 4);
		}
		else if (t == IT::SMNUM) {
			c.varOff[idx] = Alloc(c, 2, 2);
		}
		else {
			c.varOff[idx] = Alloc(c, 4, 4);
		}
	}

	// Распределение памяти для тела блока: локальные переменные и счётчики, буферы результатов вызовов text,
	// скрытые счётчики циклов.
	static void PreScan(Ctx& c, int from, int to) {
		for (int j = from; j < to; j++) {
			LT::Entry e = lt->table[j];
			if (e.lexema == LEX_ID && e.idxTi != LT_TI_NULLIDX && it->table[e.idxTi].idtype == IT::V) {
				AddVar(c, e.idxTi);
			}
			else if (e.lexema == LEX_AT) {
				IT::Entry& callee = it->table[lt->table[j - 1].idxTi];
				if (callee.iddatatype == IT::TXT && !IsLibrary(callee)) {
					c.callBuf[j] = Alloc(c, TI_TEXT_MAXSIZE + 1, 4);
				}
			}
			else if (e.lexema == LEX_REPEAT) {
				c.loopCnt[j] = Alloc(c, 4, 4);
				int k = j + 2 + e.params;
				while (lt->table[k].lexema == LEX_FILL) {
					k++;
				}
				if (lt->table[k].lexema == LEX_AS) {
					AddVar(c, lt->table[k + 1].idxTi);
					c.loopIter[j] = c.varOff[lt->table[k + 1].idxTi];
				}
				else {
					c.loopIter[j] = Alloc(c, 4, 4);
				}
			}
		}
	}

	// ---------- выражения ----------

	static IT::IDDATATYPE ResultType(IT::IDDATATYPE a, IT::IDDATATYPE b) {
		return (a == IT::SMNUM || b == IT::SMNUM) ? IT::SMNUM : IT::NUM;
	}

	static void LoadVar(Ctx& c, int idx) {
		IT::Entry& v = it->table[idx];
		int off = c.varOff[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + Mem(off));
			Line("push eax");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("movsx eax, word ptr " + Mem(off));
			Line("push eax");
		}
		else {
			Line("push dword ptr " + Mem(off));
		}
	}

	static void BinaryOp(char op, IT::IDDATATYPE t) {
		Line("pop ebx");
		Line("pop eax");
		if (op == '+') {
			Line("add eax, ebx");
		}
		else if (op == '-') {
			Line("sub eax, ebx");
		}
		else if (op == '*') {
			Line("imul eax, ebx");
		}
		else {                                           // '/' и '#': деление знаковое, к нулю
			int lz = labels++;
			int lm = labels++;
			int le = labels++;
			Line("test ebx, ebx");
			Line("jnz " + Lab(lz));
			Line("push 900");
			Line("call rterror");
			*out << Lab(lz) << ":\n";
			Line("cmp ebx, -1");                         // INT_MIN / -1 вызвало бы аппаратное исключение
			Line("jne " + Lab(lm));
			Line(op == '/' ? "neg eax" : "xor eax, eax");
			Line("jmp " + Lab(le));
			*out << Lab(lm) << ":\n";
			Line("cdq");
			Line("idiv ebx");
			if (op == '#') {
				Line("mov eax, edx");
			}
			*out << Lab(le) << ":\n";
		}
		if (t == IT::SMNUM) {
			Line("movsx eax, ax");                       // результат smallnumber - по модулю 2^16
		}
		Line("push eax");
	}

	static void CallBlock(Ctx& c, int pos, std::vector<IT::IDDATATYPE>& ts) {
		int n = lt->table[pos].params;
		IT::Entry& callee = it->table[lt->table[pos - 1].idxTi];
		// аргументы лежат на стеке слева направо, а stdcall требует справа налево: порядок меняется на обратный
		for (int a = 0; a < n / 2; a++) {
			int b = n - 1 - a;
			std::string ma = a == 0 ? "[esp]" : "[esp+" + Num(4 * a) + "]";
			std::string mb = "[esp+" + Num(4 * b) + "]";
			Line("mov eax, dword ptr " + ma);
			Line("mov ebx, dword ptr " + mb);
			Line("mov dword ptr " + ma + ", ebx");
			Line("mov dword ptr " + mb + ", eax");
		}
		for (int a = 0; a < n && !ts.empty(); a++) {
			ts.pop_back();
		}
		bool library = IsLibrary(callee);
		if (!library && callee.iddatatype == IT::TXT) {
			Line("lea eax, " + Mem(c.callBuf[pos]));
			Line("push eax");                            // скрытый параметр - буфер результата
		}
		Line("call " + (library ? callee.id : Mangle(callee.id)));
		if (callee.iddatatype != IT::VOID) {
			Line("push eax");
			ts.push_back(callee.iddatatype);
		}
	}

	// Генерация выражения: ПОЛИЗ из лексем [from, to). Значение остаётся на вершине стека (для процедуры - ничего).
	static IT::IDDATATYPE GenExpr(Ctx& c, int from, int to) {
		std::vector<IT::IDDATATYPE> ts;
		for (int j = from; j < to; j++) {
			LT::Entry e = lt->table[j];
			switch (e.lexema) {
			case LEX_ID: {
				if (j + 1 < to && lt->table[j + 1].lexema == LEX_AT) {
					break;                               // имя вызываемого блока: вызов выполняется на лексеме '@'
				}
				LoadVar(c, e.idxTi);
				ts.push_back(it->table[e.idxTi].iddatatype);
				break;
			}
			case LEX_LITERAL: {
				IT::Entry& l = it->table[e.idxTi];
				if (l.iddatatype == IT::TXT) {
					Line("push offset lit" + Num(e.idxTi));
				}
				else {
					Line("push " + Num(l.value.vint.val));
				}
				ts.push_back(l.iddatatype);
				break;
			}
			case LEX_PLUS: {                             // лексема 'v': арифметическая операция
				if (e.params == 1) {                     // унарный минус
					IT::IDDATATYPE t = ts.empty() ? IT::NUM : ts.back();
					Line("pop eax");
					Line("neg eax");
					if (t == IT::SMNUM) {
						Line("movsx eax, ax");
					}
					Line("push eax");
				}
				else {
					IT::IDDATATYPE r = ts.empty() ? IT::NUM : ts.back();
					ts.pop_back();
					IT::IDDATATYPE l = ts.empty() ? IT::NUM : ts.back();
					ts.pop_back();
					IT::IDDATATYPE t = ResultType(l, r);
					BinaryOp(e.op, t);
					ts.push_back(t);
				}
				break;
			}
			case LEX_NUMBER: {                           // преобразование типа: целевой тип в поле op
				IT::IDDATATYPE target = (IT::IDDATATYPE)e.op;
				if (target == IT::SMNUM) {
					Line("pop eax");
					Line("movsx eax, ax");
					Line("push eax");
				}
				if (!ts.empty()) {
					ts.pop_back();
				}
				ts.push_back(target);
				break;
			}
			case LEX_AT: {
				CallBlock(c, j, ts);
				break;
			}
			default: {
				break;
			}
			}
		}
		return ts.empty() ? IT::VOID : ts.back();
	}

	// ---------- инструкции ----------

	static void Store(Ctx& c, int idx) {                  // значение выражения на вершине стека -> переменная
		IT::Entry& v = it->table[idx];
		int off = c.varOff[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + Mem(off));
			Line("push eax");
			Line("call copytxt");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("pop eax");
			Line("mov word ptr " + Mem(off) + ", ax");
		}
		else {
			Line("pop dword ptr " + Mem(off));
		}
	}

	static void Default(Ctx& c, int idx) {                // объявление без инициализации: значение по умолчанию
		IT::Entry& v = it->table[idx];
		int off = c.varOff[idx];
		if (v.iddatatype == IT::TXT) {
			Line("mov byte ptr " + Mem(off) + ", 0");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("mov word ptr " + Mem(off) + ", 0");
		}
		else {
			Line("mov dword ptr " + Mem(off) + ", 0");
		}
	}

	static void Capture(Ctx& c, int idx) {
		IT::Entry& v = it->table[idx];
		int off = c.varOff[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + Mem(off));
			Line("push eax");
			Line("call inptxt");
		}
		else {
			Line("call inpnum");
			if (v.iddatatype == IT::SMNUM) {
				Line("mov word ptr " + Mem(off) + ", ax");
			}
			else {
				Line("mov dword ptr " + Mem(off) + ", eax");
			}
		}
	}

	static void Epilogue(Ctx& c) {
		Line("mov esp, ebp");
		Line("pop ebp");
		Line("ret " + Num(c.paramBytes));
	}

	static void Return(Ctx& c, int from, int to) {
		GenExpr(c, from, to);
		if (c.isMain) {
			Line("call ExitProcess");                    // значение выражения - код завершения программы
		}
		else if (c.ret == IT::TXT) {
			Line("push dword ptr [ebp+8]");              // скрытый параметр - буфер результата
			Line("call copytxt");
			Line("mov eax, dword ptr [ebp+8]");
			Epilogue(c);
		}
		else if (c.ret == IT::VOID) {
			Epilogue(c);
		}
		else {
			Line("pop eax");
			Epilogue(c);
		}
		c.returned = true;
	}

	static void Body(Ctx& c, int from, int to) {
		std::vector<Loop> loops;
		int i = from;
		while (i < to) {
			LT::Entry e = lt->table[i];
			std::map<int, int>::iterator cs = callStart.find(i);
			if (cs != callStart.end()) {                  // вызов блока как инструкция
				int semi = cs->second;
				Line("; block call, line " + Num(e.sn));
				IT::IDDATATYPE t = GenExpr(c, i, semi);
				if (t != IT::VOID) {
					Line("add esp, 4");                   // результат не используется
				}
				i = semi + 1;
				continue;
			}
			switch (e.lexema) {
			case LEX_ID: {
				int semi = FindSemi(i);
				char next = lt->table[i + 1].lexema;
				if (next == LEX_COLON) {                  // объявление: i : t ; или i : t = выражение ;
					if (lt->table[i + 3].lexema == LEX_EQUALS) {
						GenExpr(c, i + 4, semi);
						Store(c, e.idxTi);
					}
					else {
						Default(c, e.idxTi);
					}
				}
				else if (next == LEX_ASSIGN) {            // присваивание: i := выражение ;
					GenExpr(c, i + 2, semi);
					Store(c, e.idxTi);
				}
				i = semi + 1;
				break;
			}
			case LEX_CAPTURE: {
				Capture(c, lt->table[i + 1].idxTi);
				i += 3;
				break;
			}
			case LEX_PROJECT: {
				int semi = FindSemi(i);
				IT::IDDATATYPE t = GenExpr(c, i + 1, semi);
				Line(t == IT::TXT ? "call outtxt" : "call outnum");
				i = semi + 1;
				break;
			}
			case LEX_RETURN: {
				int semi = FindSemi(i);
				Return(c, i + 1, semi);
				i = semi + 1;
				break;
			}
			case LEX_REPEAT: {
				int cnt = c.loopCnt[i];
				int iter = c.loopIter[i];
				Loop lp;
				lp.label = labels;
				lp.iter = iter;
				labels += 2;
				GenExpr(c, i + 2, i + 2 + e.params);
				Line("pop dword ptr " + Mem(cnt));
				Line("mov dword ptr " + Mem(iter) + ", 0");
				*out << Lab(lp.label) << ":\n";
				Line("mov eax, dword ptr " + Mem(iter));
				Line("cmp eax, dword ptr " + Mem(cnt));
				Line("jge " + Lab(lp.label + 1));
				loops.push_back(lp);
				int k = i + 2 + e.params;
				while (lt->table[k].lexema == LEX_FILL) {
					k++;
				}
				if (lt->table[k].lexema == LEX_AS) {
					k += 2;
				}
				i = k;
				break;
			}
			case LEX_END: {
				if (!loops.empty()) {
					Loop lp = loops.back();
					loops.pop_back();
					Line("inc dword ptr " + Mem(lp.iter));
					Line("jmp " + Lab(lp.label));
					*out << Lab(lp.label + 1) << ":\n";
				}
				i++;
				break;
			}
			default: {
				i++;
				break;
			}
			}
		}
	}

	// Блок: fn имя ( параметры ) -> тип тело end; fStart - позиция fn, fEnd - позиция end
	static void Block(int fStart, int fEnd) {
		Ctx c;
		c.local = 0;
		c.returned = false;
		int p = fStart + 1;
		int nameIdx = lt->table[p].idxTi;
		IT::Entry& fe = it->table[nameIdx];
		c.isMain = lt->table[p].lexema == LEX_MAIN;
		c.ret = fe.iddatatype;
		int hidden = c.ret == IT::TXT ? 1 : 0;

		std::vector<int> params;
		while (lt->table[p].lexema != LEX_ARROW) {
			if (lt->table[p].lexema == LEX_ID && p > fStart + 1) {
				params.push_back(lt->table[p].idxTi);
			}
			p++;
		}
		int bodyStart = p + 2;                            // за стрелкой - тип результата
		c.paramBytes = 4 * ((int)params.size() + hidden);

		std::vector<int> textSlot;                        // слоты параметров text для копирования в локальные буферы
		for (size_t k = 0; k < params.size(); k++) {
			int slot = 8 + 4 * (hidden + (int)k);
			if (it->table[params[k]].iddatatype == IT::TXT) {
				c.varOff[params[k]] = Alloc(c, TI_TEXT_MAXSIZE + 1, 4);
				textSlot.push_back(slot);
			}
			else {
				c.varOff[params[k]] = slot;
				textSlot.push_back(0);
			}
		}
		PreScan(c, bodyStart, fEnd);

		std::string name = Mangle(fe.id);
		*out << "; ---- " << (c.isMain ? "main" : "block") << " ----\n";
		*out << name << " PROC\n";
		Line("push ebp");
		Line("mov ebp, esp");
		int frame = (c.local + 3) / 4 * 4;
		for (int off = 4096; off < frame; off += 4096) {  // кадр больше страницы: стек должен расти постранично
			Line("test dword ptr [esp-" + Num(off) + "], eax");
		}
		if (frame > 0) {
			Line("sub esp, " + Num(frame));
		}
		for (size_t k = 0; k < params.size(); k++) {
			if (textSlot[k] != 0) {                       // параметр text передаётся адресом: копия в локальный буфер
				Line("push dword ptr " + Mem(textSlot[k]));
				Line("lea eax, " + Mem(c.varOff[params[k]]));
				Line("push eax");
				Line("call copytxt");
			}
		}
		Body(c, bodyStart, fEnd);
		if (!c.returned && c.ret == IT::VOID) {
			Epilogue(c);
		}
		*out << name << " ENDP\n\n";
	}

	static void Code() {
		*out << ".code\n\n";
		int i = 0;
		while (i < lt->size) {
			if (lt->table[i].lexema != LEX_FUNCTION) {
				i++;
				continue;
			}
			int p = i + 1;
			while (lt->table[p].lexema != LEX_ARROW) {
				p++;
			}
			int depth = 1;                                // end блока и end циклов вложены друг в друга
			int j = p + 2;
			while (j < lt->size) {
				if (lt->table[j].lexema == LEX_REPEAT) {
					depth++;
				}
				else if (lt->table[j].lexema == LEX_END) {
					depth--;
					if (depth == 0) {
						break;
					}
				}
				j++;
			}
			Block(i, j);
			i = j + 1;
		}
		*out << "END main\n";
	}

	void Generate(LT::LexTable& lextable, IT::IdTable& idtable, std::ostream& stream) {
		out = &stream;
		lt = &lextable;
		it = &idtable;
		labels = 0;
		callStart.clear();
		for (int j = 0; j < lt->size; j++) {              // вызовы-операторы: ';' хранит начало ПОЛИЗ (Polish.cpp)
			if (lt->table[j].lexema == LEX_SEMICOLON && lt->table[j].params >= 0 && lt->table[j].params < j) {
				callStart[lt->table[j].params] = j;
			}
		}
		Head();
		Const();
		Code();
	}
}
