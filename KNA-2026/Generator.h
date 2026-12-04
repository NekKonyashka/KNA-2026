#pragma once
#include <ostream>
#include "LT.h"
#include "IT.h"

namespace GEN {
	void Generate(LT::LexTable& lt, IT::IdTable& it, std::ostream& out);
}
