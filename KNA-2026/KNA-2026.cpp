#include "stdafx.h"
using namespace std;

int _tmain(int argc, _TCHAR* argv[])
{
    setlocale(LC_ALL, "rus");
    Parm::PARM parm;
    Log::LOG log = { L"",NULL };

    try {
        parm = Parm::getparm(argc, argv);
        In::IN in = In::getin(parm.in);
        log = Log::getlog(parm.log);
        LT::LexTable lextab = LT::Create(LT_MAXSIZE - 1);

        IT::IdTable idtab = IT::Create(TI_MAXSIZE - 1);
        IT::AddLibrary(idtab);

        LEX::lexer lex = LEX::LexAnaliz(lextab, idtab, in.words);
        Log::WriteLexTable(log, lextab);
        if (lex.lextable.size == 0) {
            ERROR_THROW_IN(600, 1, 1);
        }
        MFST::Mfst mfst = MFST::Mfst(lex, GRB::getGreibach());
        Log::LOG trace = Log::getextra(log, L".trace");
        bool parsed = mfst.start(trace);
        Log::Close(trace);
        if (!parsed) {
            cout << "Синтаксическая ошибка\n";
            Error::ERROR err;
            bool any = false;
            for (short i = 0; i < MFST_DIAGN_NUMBER; i++) {
                if (mfst.getdiagnosiserror(i, err)) {
                    Log::WriteError(log, err);
                    any = true;
                }
            }
            if (!any) {
                Error::ERROR general = Error::geterror(600);
                Log::WriteError(log, general);
            }

        }
        else {
            mfst.savededucation();
            Log::WriteSyntaxRules(log, mfst);

            SEM::Diagnostics diag;
            SEM::CollectSignatures(lextab, idtab, diag);
            SEM::CheckRepeated(lextab, idtab, diag);
            SEM::CheckUsage(lextab, idtab, diag);
            SEM::CheckRecursion(lextab, idtab, diag);

            bool polished = POLISH::CheckExpressions(lextab, idtab);
            if (polished) {
                Log::WritePolish(log, lextab);
                SEM::CheckLeftOperands(lextab, idtab, diag);
                SEM::CheckTypes(lextab, idtab, diag);
                SEM::CheckWarnings(lextab, idtab, diag);
            }
            else {
                cout << "Польская запись выражений не построена\n";
                cout << "Семантический анализ прерван\n";
            }
            SEM::Finish(diag);
            Log::WriteIdTable(log, idtab);
            for (auto& w : diag.warnings) {
                Log::WriteWarning(log, w);
            }
            if (!diag.errors.empty()) {
                cout << "Семантическая ошибка\n";
                for (auto& e : diag.errors) {
                    Log::WriteError(log, e);
                }
            }
            else {
                Out::OUT out = Out::getout(parm.out);
                GEN::Generate(lextab, idtab, *out.stream);
                Out::CloseFile(out);
                cout << "Генерация кода завершена" << endl;
                Log::WriteLog(log);
                Log::WriteParm(log, parm);
                Log::WriteIn(log,in);
            }
        }
    }
    catch (Error::ERROR e) {
        cout << "Ошибка при компиляции исходного кода" << endl;
        if (log.stream != NULL) {
            Log::WriteError(log, e);
        }
        else{
            cout << "\nОшибка " << e.id << ": " << e.messages << ", строка " << e.inext.line << ", позиция " << e.inext.col << endl;
        }
    } 
    if (log.stream != NULL) {
        Log::Close(log);
    }
    return 0;
}