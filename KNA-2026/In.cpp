#include "stdafx.h"
#include "In.h"
#include <fstream>
#include "Error.h"
#include <vector>

namespace In {
	IN getin(wchar_t infile[]) {
		std::ifstream file(infile, std::ios::binary);
		if (!file.is_open()) {
			ERROR_THROW(110);
		}

		IN in{};

		in.size = file.seekg(0, file.end).tellg();
		if (in.size < 0 || in.size > IN_MAX_LEN_TEXT) {
			ERROR_THROW(110);
		}
		char* buff = new char[in.size + 1];
		std::string temp = "";

		file.seekg(0L, file.beg);

		file.read(buff, in.size);
		buff[in.size] = '\0';

		int lineStart = 0, wordCol = 0;

		for (int i = 0; i < in.size; ++i)
		{
			unsigned char ch = buff[i];
			switch (in.code[ch]) {
			case IN::F: {
				ERROR_THROW_IN(111, in.lines, i - lineStart + 1);
			}
			case IN::T: {
				if (ch == IN_CODE_ENDL) {
					if (temp != "") {
						in.words.push_back({ temp, in.lines, wordCol });
						temp = "";
					}
					in.lines++;
					lineStart = i + 1;
					break;
				}
				if (temp.empty()) {
					wordCol = i - lineStart + 1;
				}
				temp += ch;
				break;
			}
			case IN::I: {
				continue;
			}
			case IN::O:
			case IN::S: {
				if (temp != "") {
					in.words.push_back({ temp, in.lines, wordCol });
					temp = "";
				}
				int tokCol = i - lineStart + 1;

				if (ch == ' ' || ch == '\t') {
					break;
				}

				if (ch == '.') {
					if (i + 2 < in.size && buff[i + 1] == '.' && buff[i + 2] == '.') {
						while (i + 1 < in.size && buff[i + 1] != '\n') {
							++i;
						}
						break;
					}
				}

				temp = ch;
				if (ch == '\'' || ch == '\"') {
					char quote = (char)ch;
					while (i + 1 < in.size && buff[i + 1] != quote && buff[i + 1] != '\n' && buff[i + 1] != '\r') {
						temp += buff[++i];
					}
					if (i + 1 < in.size && buff[i + 1] == quote) {
						temp += buff[++i];
					}
				}

				if ((ch == ':' && i + 1 < in.size && buff[i + 1] == '=') ||
					(ch == '-' && i + 1 < in.size && buff[i + 1] == '>')) {
					temp += buff[i + 1];
					++i;
				}

				in.words.push_back({ temp, in.lines, tokCol });
				temp = "";
				break;
			}
			default: {
				continue;
			}
			}
		}

		if (temp != "") {
			in.words.push_back({ temp, in.lines, wordCol });
			temp = "";
		}

		in.text = (unsigned char*)buff;

		file.close();
		return in;
	}

}