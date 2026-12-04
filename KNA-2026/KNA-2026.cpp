#include "stdafx.h"
using namespace std;

//#define DO_TEST

int _tmain(int argc, _TCHAR* argv[])
{
    setlocale(LC_ALL, "rus");
#ifdef DO_TEST
    TEST::DoTests("../../tests");
#else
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

        MFST::Mfst mfst = MFST::Mfst(lex, GRB::getGreibach());
        Log::LOG trace = Log::getextra(log, L".trace");
        bool parsed = mfst.start(trace);
        Log::Close(trace);
        if (!parsed) {
            // все диагностики разбора попадают в журнал (на консоль их уже вывел Mfst::start)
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
            cout << "Синтаксическая ошибка\n";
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
            }
            SEM::Finish(diag);

            Log::WriteIdTable(log, idtab);
            for (auto& w : diag.warnings) {
                Log::WriteWarning(log, w);
            }
            for (auto& e : diag.errors) {
                Log::WriteError(log, e);
            }
            if (!polished) {
                cout << "Семантический анализ прерван\n";
            }
            else if (diag.errors.empty()) {
                cout << "Семантический анализ завершён без ошибок\n";
                Out::OUT out = Out::getout(parm.out);
                GEN::Generate(lextab, idtab, *out.stream);
                Out::CloseFile(out);
                cout << "Генерация кода завершена" << endl;
            }
            else {
                cout << "Семантическая ошибка\n";
            }
        }
    }
    catch (Error::ERROR e) {
        cout << "Ошибка при компиляции исходного кода" << endl;
        if (log.stream != NULL) {
            Log::WriteError(log, e);
        }
    }
    if (log.stream != NULL) {
        Log::Close(log);
    }
#endif
    return 0;
}