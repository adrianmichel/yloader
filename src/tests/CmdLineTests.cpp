#include "pch.h"
#include "CppUnitTest.h"

#include <CmdLine.h>
#include <defaults.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

std::wstring lopt(const LPCWSTR* name) {
	return L"--" + wLongName(name);
}

std::wstring sopt(const LPCWSTR* name) {
	auto shortName = wShortName(name);
	if (shortName) {
		return L"-" + *shortName;
	}
	else {
		throw std::exception();
	}
}

std::wstring larg(const LPCWSTR* name, const std::wstring& value) {
	return lopt(name) + L" \"" + value + L"\"";
}

std::wstring sarg(const LPCWSTR* name, const std::wstring& value) {
	return sopt(name) + L" \"" + value + L"\"";
}

using Opt = std::wstring(*)(const LPCWSTR*);
using Arg = std::wstring(*)(const LPCWSTR*, const std::wstring&);

namespace tests
{
	TEST_CLASS(tests)
	{
	public:

		TEST_METHOD(HelpTest)
		{
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.help());

			CmdLine cl2(lopt(COMMAND_LINE_HELP));
			Assert::IsTrue(cl2.help());

			CmdLine cl3(sopt(COMMAND_LINE_HELP));
			Assert::IsTrue(cl3.help());
		}

		TEST_METHOD(AutoStartTest) {
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.autoStart().isSet());

			CmdLine cl2(lopt(AUTO_START));
			Assert::IsTrue(cl2.autoStart());

			CmdLine cl3(sopt(AUTO_START));
			Assert::IsTrue(cl3.autoStart());
		}

		TEST_METHOD(AdjustTest) {
			// not on the cl
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.autoStart().isSet());

			// needs an argument
			auto test1 = [](Opt f) {
				Assert::ExpectException< CmdLineException >([&f]() { CmdLine cl2(f(ADJUST)); });
			};

			test1(lopt);
			test1(sopt);


			auto test2 = [](Arg f) {
				CmdLine cl1(f(ADJUST, L"true"));
				Assert::IsTrue(cl1.adjust());

				CmdLine cl2(f(ADJUST, L"false"));
				Assert::IsFalse(cl2.adjust());
			};

			test2(larg);
			test2(sarg);
		}

		TEST_METHOD(MissingPricesHandlingTest) {
			// not on the cl, so the default is used
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.handlingMissingPrices().isSet());
			Assert::IsFalse(cl1.get<bool>(&CmdLine::handlingMissingPrices, DEFAULT_SKIP_MISSING_PRICES));

			// needs an argument
			for (Opt f : { lopt, sopt }) {
				Assert::ExpectException< CmdLineException >([f]() { CmdLine cl2(f(HANDLING_MISSING_PRICES)); });
			}

			for (Arg f : { larg, sarg }) {
				CmdLine cl3(f(HANDLING_MISSING_PRICES, L"1"));
				Assert::IsTrue(cl3.handlingMissingPrices());

				CmdLine cl4(f(HANDLING_MISSING_PRICES, L"0"));
				Assert::IsTrue(cl4.handlingMissingPrices().isSet());
				Assert::IsFalse(cl4.handlingMissingPrices());
			}
		}

		// this one has no short name
		TEST_METHOD(WaitWhenRefusedTest) {
			// not on the cl, so the default is used
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.waitWhenRefused().isSet());
			Assert::IsFalse(cl1.get<bool>(&CmdLine::waitWhenRefused, DEFAULT_WAIT_WHEN_REFUSED));

			// needs an argument
			Assert::ExpectException< CmdLineException >([]() { CmdLine cl2(lopt(WAIT_WHEN_REFUSED)); });

			CmdLine cl3(larg(WAIT_WHEN_REFUSED, L"1"));
			Assert::IsTrue(cl3.waitWhenRefused());

			CmdLine cl4(larg(WAIT_WHEN_REFUSED, L"0"));
			Assert::IsTrue(cl4.waitWhenRefused().isSet());
			Assert::IsFalse(cl4.waitWhenRefused());
		}

		// this one has no short name
		TEST_METHOD(IncludeBetasTest) {
			// not on the cl, so the default is used
			CmdLine cl1(L"");
			Assert::IsFalse(cl1.includeBetas().isSet());
			Assert::IsTrue(cl1.get<bool>(&CmdLine::includeBetas, DEFAULT_INCLUDE_BETAS));

			// needs an argument
			Assert::ExpectException< CmdLineException >([]() { CmdLine cl2(lopt(INCLUDE_BETAS)); });

			CmdLine cl3(larg(INCLUDE_BETAS, L"1"));
			Assert::IsTrue(cl3.includeBetas());

			CmdLine cl4(larg(INCLUDE_BETAS, L"0"));
			Assert::IsTrue(cl4.includeBetas().isSet());
			Assert::IsFalse(cl4.includeBetas());
		}
	};
}
