// SPDX-FileCopyrightText: 2026 adecc Systemhaus GmbH
// SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0

#include <adecc/cpp_core/type_projections.h>
#include <adecc/cpp_core/type_transformations.h>

#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
   namespace p = adecc::projection;
   template<typename... types_ty>
   using List = adecc::defined_type_list<types_ty...>;

   template<typename from_ty, typename to_ty, typename row_ty, typename... bindings_ty>
   concept Projectable = requires(row_ty&& aRow, bindings_ty&&... aBindings) {
      { adecc::Projection<from_ty, to_ty>(std::forward<row_ty>(aRow),
         std::forward<bindings_ty>(aBindings)...) } -> std::same_as<typename to_ty::type_list>;
      };

   using One = List<int>;
   using Two = List<int, int>;
   using Three = List<int, int, int>;
   using Move = List<std::unique_ptr<int>>;
   using MoveTwice = List<std::unique_ptr<int>, std::unique_ptr<int>>;
   using Text = List<std::string>;

   static_assert(adecc::Projection<One, One>(std::tuple{7}, p::BindSource<0, 0>()) == std::tuple{7});
   static_assert(adecc::Projection<Three, Two>(std::tuple{1, 2, 3},
      p::BindSource<0, 0>(), p::BindSource<2, 1>()) == std::tuple{1, 3});
   static_assert(adecc::Projection<One, Three>(std::tuple{7},
      p::BindDefault<0>(), p::BindSource<0, 1>(), p::BindValue<2>(9)) == std::tuple{0, 7, 9});
   static_assert(adecc::Projection<Two, Two>(std::tuple{1, 2},
      p::BindSource<0, 1>(), p::BindSource<1, 0>()) == std::tuple{2, 1});
   static_assert(adecc::Projection<One, Two>(std::tuple{4},
      p::BindSource<0, 0>(), p::BindCompute<1, 0, 0>([](int iA, int iB) { return iA + iB; }))
      == std::tuple{4, 8});
   static_assert(adecc::Projection<One, One>(std::tuple{4},
      p::BindCompute<0, 0>([](int iValue) { return 2 * iValue; }))
      == std::tuple{8});
   static_assert(!Projectable<One, Two, One::type_list>);
   static_assert(!Projectable<Two, One, Two::type_list>);
   static_assert(!Projectable<One, One, One::type_list>);
   static_assert(!Projectable<Two, Two, Two::type_list, decltype(p::BindSource<0, 0>())>);
   static_assert(!Projectable<One, One, One::type_list, decltype(p::BindSource<0, 0>()), decltype(p::BindDefault<0>())>);
   static_assert(adecc::Projection<Three, One>(std::tuple{1, 2, 3}, p::BindValue<0>(8)) == std::tuple{8});
   static_assert(!Projectable<One, One, One::type_list, decltype(p::BindSource<1, 0>())>);
   static_assert(!Projectable<One, One, One::type_list, decltype(p::BindSource<0, 1>())>);
   static_assert(!Projectable<One, Two, One::type_list,
      decltype(p::BindValue<0>(1)), decltype(p::BindDefault<0>())>);
   static_assert(!Projectable<One, One, One::type_list,
      decltype(p::BindCompute<0, 1>([](int iValue) { return iValue; }))>);
   static_assert(!Projectable<One, One, One::type_list,
      decltype(p::BindCompute<0, 0>([](std::string const&) { return 1; }))>);
   static_assert(!Projectable<One, One, One::type_list,
      decltype(p::BindCompute<0, 0>([](int) {}))>);
   static_assert(!Projectable<Move, Move, Move::type_list&, decltype(p::BindSource<0, 0>())>);
   static_assert(Projectable<Move, Move, Move::type_list, decltype(p::BindSource<0, 0>())>);
   static_assert(!Projectable<Move, MoveTwice, Move::type_list,
      decltype(p::BindSource<0, 0>()), decltype(p::BindSource<0, 1>())>);
   static_assert(!Projectable<Text, One, Text::type_list,
      decltype(p::BindMapping<0, 0>(std::map<int, int>{}))>);

   /** \brief Checks a runtime acceptance condition.
   \param boCondition Condition to verify.
   \param svMessage Failure description.
   \throw std::runtime_error If the condition is false.
   */
   void Check(bool boCondition, std::string_view svMessage) {
      if(!boCondition) throw std::runtime_error{std::string{svMessage}};
      }

   struct Information {
      std::string strName;
      int iCount;
      };

   struct Counts {
      int iCopies{};
      int iMoves{};
      };

   struct Counted {
      Counts* pCounts;
      std::string strValue;
      Counted(Counts& aCounts, std::string strInput)
         : pCounts{&aCounts}, strValue{std::move(strInput)} {}
      Counted(Counted const& aOther)
         : pCounts{aOther.pCounts}, strValue{aOther.strValue} {
         ++pCounts->iCopies;
         }
      Counted(Counted&& aOther) noexcept
         : pCounts{aOther.pCounts}, strValue{std::move(aOther.strValue)} {
         ++pCounts->iMoves;
         }
      };

   /** \brief Exercises structural operations, conversions and mapping diagnostics. */
   void TestStructure() {
      using From = List<int, std::string, std::string, int>;
      using To = List<int, int, std::string, std::string, bool, int>;
      From::type_list aRow{7, "name", "expansion", 42};
      std::map<std::string, int> const mpId{{"expansion", 12}};
      std::map<std::string, std::string> const mpName{{"expansion", "Expansion"}};
      auto aResult = adecc::Projection<From, To>(aRow,
         p::BindSource<0, 0>(),
         p::BindMapping<2, 1>(mpId),
         p::BindSource<1, 2>(),
         p::BindMapping<2, 3>(mpName),
         p::BindCompute<4, 2>([](std::string const& strType) { return strType == "expansion"; }),
         p::BindSource<3, 5>());
      Check(aResult == To::type_list{7, 12, "name", "Expansion", true, 42}, "multiple mappings");
      Check(std::get<2>(aRow) == "expansion", "mapping must preserve source");

      using Wide = List<long long>;
      Check(adecc::Projection<One, Wide>(std::tuple{9}, p::BindSource<0, 0>()) == Wide::type_list{9},
         "automatic conversion of explicitly bound source");
      Check(adecc::Transform<One, One>(std::tuple{9}) == std::tuple{9},
         "legacy Transform coexistence");

      using Optional = List<int, std::optional<int>>;
      Check(adecc::Projection<One, Optional>(std::tuple{9}, p::BindSource<0, 0>(), p::BindDefault<1>())
         == Optional::type_list{9, std::nullopt}, "optional default");

      try {
         (void)adecc::Projection<Text, One>(std::tuple{std::string{"unknown"}},
            p::BindMapping<0, 0>(mpId));
         throw std::runtime_error{"missing key was accepted"};
         }
      catch(std::out_of_range const& aError) {
         std::string_view svError{aError.what()};
         Check(svError.contains("source index 0") && svError.contains("target index 0") &&
            svError.contains("unknown"), "qualified mapping error");
         }
      }

   /** \brief Tests member projections, generators and repeated source indices. */
   void TestCompute() {
      using From = List<Information>;
      using To = List<std::string, int>;
      auto aResult = adecc::Projection<From, To>(
         From::type_list{Information{"name", 42}},
         p::BindCompute<0, 0>(&Information::strName),
         p::BindCompute<1, 0>(&Information::iCount));
      Check(aResult == To::type_list{"name", 42}, "member pointers");

      using Size = List<std::string, std::size_t>;
      Check(adecc::Projection<Text, Size>(Text::type_list{"abc"},
         p::BindSource<0, 0>(), p::BindCompute<1, 0>(&std::string::size)) == Size::type_list{"abc", 3},
         "unary compute with explicit transfer");

      int iCounter{};
      auto aGenerator = p::BindCompute<1>([&iCounter] { return ++iCounter; });
      Check(adecc::Projection<One, Two>(std::tuple{7}, p::BindSource<0, 0>(), aGenerator) == std::tuple{7, 1},
         "first generated value");
      Check(adecc::Projection<One, Two>(std::tuple{7}, p::BindSource<0, 0>(), aGenerator) == std::tuple{7, 2},
         "second generated value");

      auto const aConstant = p::BindValue<1>(std::string{"constant"});
      using Pair = List<int, std::string>;
      Check(adecc::Projection<One, Pair>(std::tuple{7}, p::BindSource<0, 0>(), aConstant) == Pair::type_list{7, "constant"},
         "const reusable binding");
      Check(adecc::Projection<One, Pair>(std::tuple{8}, p::BindSource<0, 0>(), aConstant) == Pair::type_list{8, "constant"},
         "repeated reusable binding");

      Check(adecc::Projection<Text, One>(Text::type_list{"abc"},
         p::BindMapping<0, 0>([](std::string const& strKey) { return static_cast<int>(strKey.size()); }))
         == std::tuple{3}, "callable mapping");
      }

   /** \brief Models a persistent row with primary-key-only ordering.
   \details Supplies the same key constructor and read interface used by system data.
   */
   struct AccountTypeRow {
      std::tuple<int, std::string, std::string> aData;

      explicit AccountTypeRow(int iKey) : aData{iKey, {}, {}} {}
      AccountTypeRow(int iKey, std::string strName, std::string strCode)
         : aData{iKey, std::move(strName), std::move(strCode)} {}

      bool operator<(AccountTypeRow const& aOther) const {
         return std::get<0>(aData) < std::get<0>(aOther.aData);
         }

      decltype(auto) Data() const { return (aData); }

      template<std::size_t Index>
      decltype(auto) Get() const { return std::get<Index>(aData); }

      std::string const& Denotation() const { return Get<1>(); }
      std::string const& Abbreviation() const { return Get<2>(); }
      };

   using AccountTable = std::set<AccountTypeRow>;

   template<auto Selector, typename table_ty>
   concept TableBindable = requires(table_ty&& aTable) {
      p::BindMapping<0, 0, Selector>(std::forward<table_ty>(aTable));
      };

   static_assert(TableBindable<1, AccountTable&>);
   static_assert(TableBindable<2, AccountTable const&>);
   static_assert(TableBindable<&AccountTypeRow::Denotation, AccountTable&>);
   static_assert(!TableBindable<-1, AccountTable&>);
   static_assert(!TableBindable<3, AccountTable&>);
   static_assert(!TableBindable<nullptr, AccountTable&>);
   static_assert(!TableBindable<[](AccountTypeRow const&) {}, AccountTable&>);
   static_assert(!TableBindable<1, AccountTable>);

   using TableBinding = decltype(p::BindMapping<0, 0, 1>(std::declval<AccountTable&>()));
   static_assert(Projectable<One, Text, One::type_list, TableBinding>);
   static_assert(!Projectable<Text, Text, Text::type_list, TableBinding>);
   static_assert(std::same_as<decltype(adecc::projection_detail::SelectValue<1>(
      std::declval<AccountTypeRow const&>())), std::string const&>);

   /** \brief Exercises compile-time selectors and value-table lookup diagnostics.
   \details Checks const tables, repeated source keys and reusable bindings.
   \throw std::runtime_error If an acceptance condition fails.
   */
   void TestValueTable() {
      AccountTable const setAccountTypes{
         AccountTypeRow{1, "Asset", "A"},
         AccountTypeRow{2, "Liability", "L"}
         };
      using Result = List<std::string, std::string, std::string, std::string>;
      auto aBinding = p::BindMapping<0, 0, &AccountTypeRow::Denotation>(setAccountTypes);
      auto aResult = adecc::Projection<One, Result>(std::tuple{2},
         aBinding,
         p::BindMapping<0, 1, &AccountTypeRow::Abbreviation>(setAccountTypes),
         p::BindMapping<0, 2, 1>(setAccountTypes),
         p::BindMapping<0, 3, []<typename row_ty>(row_ty const& aRow) {
            return aRow.Denotation() + " (" + aRow.Abbreviation() + ")";
            }>(setAccountTypes));
      Check(aResult == Result::type_list{"Liability", "L", "Liability", "Liability (L)"},
         "value table selectors");
      Check(adecc::Projection<One, Text>(std::tuple{1}, aBinding) == Text::type_list{"Asset"},
         "reusable table binding");

      AccountTable setMutable = setAccountTypes;
      auto aMutableBinding = p::BindMapping<0, 0, 2>(setMutable);
      setMutable.emplace(3, "Equity", "E");
      Check(adecc::Projection<One, Text>(std::tuple{3}, aMutableBinding) == Text::type_list{"E"},
         "table referenced rather than copied");

      try {
         (void)adecc::Projection<One, Text>(std::tuple{99}, aBinding);
         throw std::runtime_error{"missing value table key was accepted"};
         }
      catch(std::out_of_range const& aError) {
         std::string_view svError{aError.what()};
         Check(svError.contains("source index 0") && svError.contains("target index 0") &&
            svError.contains("99"), "qualified value table mapping error");
         }
      }

   /** \brief Checks move-only transfer and safe repeated reads. */
   void TestOwnership() {
      Move::type_list aMove{std::make_unique<int>(42)};
      auto aMoved = adecc::Projection<Move, Move>(std::move(aMove), p::BindSource<0, 0>());
      Check(!std::get<0>(aMove) && std::get<0>(aMoved) && *std::get<0>(aMoved) == 42,
         "move-only transfer");

      using Single = List<Counted>;
      using Repeated = List<Counted, Counted>;
      Counts aCounts;
      Single::type_list aRow{Counted{aCounts, "retained"}};
      aCounts = {};
      auto aRepeated = adecc::Projection<Single, Repeated>(std::move(aRow),
         p::BindSource<0, 0>(), p::BindSource<0, 1>());
      Check(aCounts.iCopies == 2 && std::get<0>(aRow).strValue == "retained" &&
         std::get<0>(aRepeated).strValue == "retained" &&
         std::get<1>(aRepeated).strValue == "retained", "repeated source copies");
      aCounts = {};
      auto aSingle = adecc::Projection<Single, Single>(std::move(aRow), p::BindSource<0, 0>());
      Check(aCounts.iCopies == 0 && aCounts.iMoves > 0 &&
         std::get<0>(aSingle).strValue == "retained", "unique source moves");

      Move::type_list aRead{std::make_unique<int>(11)};
      auto aValues = adecc::Projection<Move, Two>(std::move(aRead),
         p::BindCompute<0, 0>([](std::unique_ptr<int> const& pValue) { return *pValue; }),
         p::BindCompute<1, 0>([](std::unique_ptr<int> const& pValue) { return *pValue + 1; }));
      Check(aValues == std::tuple{11, 12} && std::get<0>(aRead), "repeated move-only observation");
      }

   /** \brief Verifies lazy range use without a materialized intermediate. */
   void TestRange() {
      std::vector<One::type_list> vecRows{{1}, {2}, {3}};
      int iCalls{};
      auto aRange = vecRows | std::views::transform([&iCalls](auto const& aRow) {
         return adecc::Projection<One, Two>(aRow,
            p::BindSource<0, 0>(),
            p::BindCompute<1, 0>([&iCalls](int iValue) {
               ++iCalls;
               return iValue * 2;
               }));
         });
      Check(iCalls == 0, "lazy construction");
      std::vector<Two::type_list> vecResult;
      for(auto aRow : aRange) vecResult.emplace_back(std::move(aRow));
      Check(iCalls == 3 && vecResult == std::vector<Two::type_list>{{1, 2}, {2, 4}, {3, 6}},
         "lazy projection results");
      }
   }

/** \brief Executes independent projection acceptance tests.
\returns Zero on success, one on failure.
*/
int main() {
   try {
      TestStructure();
      TestCompute();
      TestValueTable();
      TestOwnership();
      TestRange();
      std::cout << "Projection tests PASS\n";
      return 0;
      }
   catch(std::exception const& aError) {
      std::cerr << "Projection tests FAIL: " << aError.what() << '\n';
      return 1;
      }
   }
