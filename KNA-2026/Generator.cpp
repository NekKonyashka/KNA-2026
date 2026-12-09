#include "Generator.h"
#include "Error.h"
#include <map>
#include <string>
#include <vector>
#include <sstream>

namespace GEN {
	struct Ctx {                        
		std::map<int, std::string> varMem;  
		std::map<int, std::string> callBuf; 
		std::map<int, std::string> loopCnt;
		std::map<int, std::string> loopIter; 
		IT::IDDATATYPE ret;               
		bool isMain;
		int paramBytes;                 
		bool returned;                   
	};

	struct Loop {                       
		int label;
		std::string iter;
	};

	static std::ostream* out;
	static LT::LexTable* lt;
	static IT::IdTable* it;
	static int labels;
	static std::map<int, int> callStart;  
	static std::vector<std::string> dataLines;  

	static void Line(const std::string& s) {
		*out << "\t" << s << "\n";
	}

	static std::string Num(int n) {
		return std::to_string(n);
	}

	static std::string Mem(int off) {                          
		return "[ebp+" + Num(off) + "]";
	}

	static std::string Lab(int n) {
		return "L" + Num(n);
	}

	static std::string Mangle(const std::string& name) {     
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

	static bool IsLibrary(IT::Entry& e) {                     
		return e.idtype == IT::F && e.idxfirstLE < 0;
	}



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


	static void Data() {
		*out << ".data\n";
		for (size_t k = 0; k < dataLines.size(); k++) {
			*out << dataLines[k] << "\n";
		}
		*out << "\n";
	}

	static std::string SafeName(const std::string& name) {    
		static const char* hex = "0123456789ABCDEF";
		std::string r = "";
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

	static std::string NewData(const std::string& name, IT::IDDATATYPE t) {
		if (t == IT::TXT) {
			dataLines.push_back("\t" + name + " BYTE " + Num(TI_TEXT_MAXSIZE + 1) + " dup(0)");
		}
		else if (t == IT::SMNUM) {
			dataLines.push_back("\t" + name + " WORD 0");
		}
		else {
			dataLines.push_back("\t" + name + " DWORD 0");
		}
		return name;
	}

	static void AddVar(Ctx& c, int idx) {
		if (c.varMem.find(idx) != c.varMem.end()) {
			return;
		}
		IT::Entry& v = it->table[idx];
		c.varMem[idx] = NewData("v" + Num(idx) + "_" + SafeName(v.id), v.iddatatype);
	}


	static void PreScan(Ctx& c, int from, int to) {
		for (int j = from; j < to; j++) {
			LT::Entry e = lt->table[j];
			if (e.lexema == LEX_ID && e.idxTi != LT_TI_NULLIDX && it->table[e.idxTi].idtype == IT::V) {
				AddVar(c, e.idxTi);
			}
			else if (e.lexema == LEX_AT) {
				IT::Entry& callee = it->table[lt->table[j - 1].idxTi];
				if (callee.iddatatype == IT::TXT && !IsLibrary(callee)) {
					c.callBuf[j] = NewData("cb" + Num(j), IT::TXT);
				}
			}
			else if (e.lexema == LEX_REPEAT) {
				c.loopCnt[j] = NewData("lc" + Num(j), IT::NUM);
				int k = j + 2 + e.params;
				while (lt->table[k].lexema == LEX_FILL) {
					k++;
				}
				if (lt->table[k].lexema == LEX_AS) {
					AddVar(c, lt->table[k + 1].idxTi);
					c.loopIter[j] = c.varMem[lt->table[k + 1].idxTi];
				}
				else {
					c.loopIter[j] = NewData("li" + Num(j), IT::NUM);
				}
			}
		}
	}


	static IT::IDDATATYPE ResultType(IT::IDDATATYPE a, IT::IDDATATYPE b) {
		return (a == IT::SMNUM || b == IT::SMNUM) ? IT::SMNUM : IT::NUM;
	}

	static void LoadVar(Ctx& c, int idx) {
		IT::Entry& v = it->table[idx];
		std::string m = c.varMem[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + m);
			Line("push eax");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("movsx eax, word ptr " + m);
			Line("push eax");
		}
		else {
			Line("push dword ptr " + m);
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
		else {                                           
			int lz = labels++;
			int lm = labels++;
			int le = labels++;
			Line("test ebx, ebx");
			Line("jnz " + Lab(lz));
			Line("push 900");
			Line("call rterror");
			*out << Lab(lz) << ":\n";
			Line("cmp ebx, -1");                        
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
			Line("movsx eax, ax");                      
		}
		Line("push eax");
	}

	static void CallBlock(Ctx& c, int pos, std::vector<IT::IDDATATYPE>& ts) {
		int n = lt->table[pos].params;
		IT::Entry& callee = it->table[lt->table[pos - 1].idxTi];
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
			Line("lea eax, " + c.callBuf[pos]);
			Line("push eax");                            
		}
		Line("call " + (library ? callee.id : Mangle(callee.id)));
		if (callee.iddatatype != IT::VOID) {
			Line("push eax");
			ts.push_back(callee.iddatatype);
		}
	}

	
	static IT::IDDATATYPE GenExpr(Ctx& c, int from, int to) {
		std::vector<IT::IDDATATYPE> ts;
		for (int j = from; j < to; j++) {
			LT::Entry e = lt->table[j];
			switch (e.lexema) {
			case LEX_ID: {
				if (j + 1 < to && lt->table[j + 1].lexema == LEX_AT) {
					break;                              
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
			case LEX_PLUS: {                             
				if (e.params == 1) {                     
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
			case LEX_NUMBER: {                           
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



	static void Store(Ctx& c, int idx) {                  
		IT::Entry& v = it->table[idx];
		std::string m = c.varMem[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + m);
			Line("push eax");
			Line("call copytxt");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("pop eax");
			Line("mov word ptr " + m + ", ax");
		}
		else {
			Line("pop dword ptr " + m);
		}
	}

	static void Default(Ctx& c, int idx) {                
		IT::Entry& v = it->table[idx];
		std::string m = c.varMem[idx];
		if (v.iddatatype == IT::TXT) {
			Line("mov byte ptr " + m + ", 0");
		}
		else if (v.iddatatype == IT::SMNUM) {
			Line("mov word ptr " + m + ", 0");
		}
		else {
			Line("mov dword ptr " + m + ", 0");
		}
	}

	static void Capture(Ctx& c, int idx) {
		IT::Entry& v = it->table[idx];
		std::string m = c.varMem[idx];
		if (v.iddatatype == IT::TXT) {
			Line("lea eax, " + m);
			Line("push eax");
			Line("call inptxt");
		}
		else {
			Line("call inpnum");
			if (v.iddatatype == IT::SMNUM) {
				Line("mov word ptr " + m + ", ax");
			}
			else {
				Line("mov dword ptr " + m + ", eax");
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
			Line("call ExitProcess");                   
		}
		else if (c.ret == IT::TXT) {
			Line("push dword ptr [ebp+8]");              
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
			if (cs != callStart.end()) {                  
				int semi = cs->second;
				Line("; block call, line " + Num(e.sn));
				IT::IDDATATYPE t = GenExpr(c, i, semi);
				if (t != IT::VOID) {
					Line("add esp, 4");                   
				}
				i = semi + 1;
				continue;
			}
			switch (e.lexema) {
			case LEX_ID: {
				int semi = FindSemi(i);
				char next = lt->table[i + 1].lexema;
				if (next == LEX_COLON) {                  
					if (lt->table[i + 3].lexema == LEX_EQUALS) {
						GenExpr(c, i + 4, semi);
						Store(c, e.idxTi);
					}
					else {
						Default(c, e.idxTi);
					}
				}
				else if (next == LEX_ASSIGN) {            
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
				std::string cnt = c.loopCnt[i];
				std::string iter = c.loopIter[i];
				Loop lp;
				lp.label = labels;
				lp.iter = iter;
				labels += 2;
				GenExpr(c, i + 2, i + 2 + e.params);
				Line("pop dword ptr " + cnt);
				Line("mov dword ptr " + iter + ", 0");
				*out << Lab(lp.label) << ":\n";
				Line("mov eax, dword ptr " + iter);
				Line("cmp eax, dword ptr " + cnt);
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
					Line("inc dword ptr " + lp.iter);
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

	
	static void Block(int fStart, int fEnd) {
		Ctx c;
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
		int bodyStart = p + 2;                            
		c.paramBytes = 4 * ((int)params.size() + hidden);

		std::vector<int> textSlot;                       
		for (size_t k = 0; k < params.size(); k++) {
			int slot = 8 + 4 * (hidden + (int)k);
			if (it->table[params[k]].iddatatype == IT::TXT) {
				c.varMem[params[k]] = NewData("v" + Num(params[k]) + "_" + SafeName(it->table[params[k]].id), IT::TXT);
				textSlot.push_back(slot);
			}
			else {
				c.varMem[params[k]] = Mem(slot);
				textSlot.push_back(0);
			}
		}
		PreScan(c, bodyStart, fEnd);

		std::string name = Mangle(fe.id);
		*out << name << " PROC\n";
		Line("push ebp");
		Line("mov ebp, esp");
		for (size_t k = 0; k < params.size(); k++) {
			if (textSlot[k] != 0) {                      
				Line("push dword ptr " + Mem(textSlot[k]));
				Line("lea eax, " + c.varMem[params[k]]);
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
			int depth = 1;                               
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
		for (int j = 0; j < lt->size; j++) {             
			if (lt->table[j].lexema == LEX_SEMICOLON && lt->table[j].params >= 0 && lt->table[j].params < j) {
				callStart[lt->table[j].params] = j;
			}
		}
		dataLines.clear();
		std::ostringstream code;                          
		out = &code;
		Code();
		out = &stream;
		Head();
		Const();
		Data();
		*out << code.str();
	}
}
