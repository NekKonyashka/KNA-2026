#pragma once
#include <vector>
#include "Error.h"
#include "LT.h"
#include "IT.h"

namespace SEM {

	struct Diagnostics {
		std::vector<Error::ERROR> errors;
		std::vector<Error::ERROR> warnings;
	};


	void CollectSignatures(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);	
	void CheckRepeated(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);		
	void CheckUsage(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);		
	void CheckRecursion(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);

	void CheckLeftOperands(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);	
	void CheckTypes(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);			
	void CheckWarnings(LT::LexTable& lt, IT::IdTable& it, Diagnostics& d);		

	void Finish(Diagnostics& d);
}
