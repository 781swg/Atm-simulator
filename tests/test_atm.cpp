#include "atm.h"

#include <gtest/gtest.h>
#include <limits>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <sstream>
#include <stdexcept>

class ATMTest : public ::testing::Test {
protected:
    ATM atm;
    Card card{"0001"};
    void SetUp() override {
        atm.insertCard(card);
        ASSERT_TRUE(atm.login("1234"));
    }
};

TEST_F(ATMTest, DepositUpdatesNotesAndBalance) {
    atm.deposit({1, 2, 1});
    EXPECT_EQ(atm.getBalance(), 3100);
    EXPECT_EQ(atm.getCash(), 12100);
    EXPECT_EQ(atm.getCassettes()[0].getCount(), 21);
    EXPECT_EQ(atm.getCassettes()[1].getCount(), 12);
    EXPECT_EQ(atm.getCassettes()[2].getCount(), 4);
    ASSERT_EQ(atm.getHistory().size(), 1u);
    EXPECT_EQ(atm.getHistory().back().getResult(), "Success");
    EXPECT_EQ(atm.getHistory().back().getAmount(), 2100);
}

TEST_F(ATMTest, WithdrawUpdatesBothBalances) {
    const auto notes = atm.withdraw(600);
    EXPECT_EQ(notes, (std::array<int, 3>{1, 1, 0}));
    EXPECT_EQ(atm.getBalance(), 400);
    EXPECT_EQ(atm.getCash(), 9400);
    EXPECT_EQ(atm.getCassettes()[0].getCount(), 19);
    EXPECT_EQ(atm.getCassettes()[1].getCount(), 9);
}

TEST_F(ATMTest, CancelledOperationsKeepMoneyUnchanged) {
    atm.deposit({1, 0, 0}, false);
    EXPECT_EQ(atm.withdraw(500, false), (std::array<int, 3>{}));
    EXPECT_EQ(atm.getBalance(), 1000);
    EXPECT_EQ(atm.getCash(), 10000);
    ASSERT_EQ(atm.getHistory().size(), 2u);
    EXPECT_EQ(atm.getHistory()[0].getResult(), "Cancelled");
    EXPECT_EQ(atm.getHistory()[1].getResult(), "Cancelled");
}

TEST_F(ATMTest, InvalidOperationsAreRecordedWithoutChangingMoney) {
    EXPECT_THROW(atm.deposit({-1, 0, 0}), std::invalid_argument);
    EXPECT_THROW(atm.deposit({0, 0, 0}), std::invalid_argument);
    EXPECT_THROW(atm.withdraw(0), std::invalid_argument);
    EXPECT_THROW(atm.withdraw(-100), std::invalid_argument);
    EXPECT_THROW(atm.withdraw(1100), std::invalid_argument);
    EXPECT_THROW(atm.withdraw(150), std::invalid_argument);
    EXPECT_EQ(atm.getBalance(), 1000);
    EXPECT_EQ(atm.getCash(), 10000);
    ASSERT_EQ(atm.getHistory().size(), 6u);
    for (const auto& operation : atm.getHistory()) {
        EXPECT_EQ(operation.getResult(), "Rejected");
        EXPECT_FALSE(operation.getMessage().empty());
    }
}

TEST_F(ATMTest, OverflowDoesNotChangeMoney) {
    EXPECT_THROW(atm.deposit({std::numeric_limits<int>::max(), 0, 0}), std::overflow_error);
    EXPECT_EQ(atm.getBalance(), 1000);
    EXPECT_EQ(atm.getCash(), 10000);
    EXPECT_EQ(atm.getHistory().back().getResult(), "Rejected");
}

TEST_F(ATMTest, CardReturnEndsSessionButKeepsHistory) {
    atm.deposit({1, 0, 0});
    atm.ejectCard();
    EXPECT_FALSE(atm.hasCard());
    EXPECT_THROW(atm.getBalance(), std::logic_error);
    EXPECT_THROW(atm.getHistory(), std::logic_error);
    EXPECT_THROW(atm.deposit({1, 0, 0}), std::logic_error);
    EXPECT_THROW(atm.withdraw(100), std::logic_error);
    EXPECT_THROW(atm.login("1234"), std::logic_error);
    atm.insertCard(card);
    ASSERT_TRUE(atm.login("1234"));
    EXPECT_EQ(atm.getBalance(), 1100);
    EXPECT_EQ(atm.getHistory().size(), 1u);
}

TEST_F(ATMTest, WrongAndDuplicateCardsAreRejected) {
    EXPECT_THROW(atm.insertCard(card), std::logic_error);
    atm.ejectCard();
    EXPECT_THROW(atm.insertCard(Card("other")), std::invalid_argument);
    EXPECT_FALSE(atm.hasCard());
}

TEST_F(ATMTest, ReturningCardDoesNotResetPINBlock) {
    for (int i = 0; i < 3; ++i) {
        atm.ejectCard();
        atm.insertCard(card);
        EXPECT_FALSE(atm.login("0000"));
    }
    EXPECT_TRUE(atm.isBlocked());
    atm.ejectCard();
    atm.insertCard(card);
    EXPECT_FALSE(atm.login("1234"));
    EXPECT_EQ(atm.getRemainingAttempts(), 0);
    EXPECT_THROW(atm.withdraw(100), std::logic_error);
}

TEST_F(ATMTest, SuccessfulPINResetsErrorCount) {
    EXPECT_FALSE(atm.login("0000"));
    EXPECT_EQ(atm.getRemainingAttempts(), 2);
    EXPECT_TRUE(atm.login("1234"));
    EXPECT_EQ(atm.getRemainingAttempts(), 3);
}

TEST_F(ATMTest, InsufficientCashAndImpossibleNotesAreDifferentFailures) {
    ATM scarce({0, 0, 1});
    scarce.insertCard(card);
    ASSERT_TRUE(scarce.login("1234"));
    EXPECT_THROW(scarce.withdraw(500), std::invalid_argument);
    EXPECT_EQ(scarce.getHistory().back().getMessage(), "Cannot assemble the amount with available notes");
    EXPECT_EQ(scarce.getBalance(), 1000);
    EXPECT_EQ(scarce.getCash(), 1000);
    ATM empty({0, 0, 0});
    empty.insertCard(card);
    ASSERT_TRUE(empty.login("1234"));
    EXPECT_THROW(empty.withdraw(100), std::invalid_argument);
    EXPECT_EQ(empty.getHistory().back().getMessage(), "Insufficient ATM cash");
}

TEST_F(ATMTest, CanUseSmallerNotesInsteadOfThousands) {
    ATM smaller({5, 1, 0});
    smaller.insertCard(card);
    ASSERT_TRUE(smaller.login("1234"));
    EXPECT_EQ(smaller.withdraw(1000), (std::array<int, 3>{5, 1, 0}));
    EXPECT_EQ(smaller.getBalance(), 0);
    EXPECT_EQ(smaller.getCash(), 0);
}

TEST_F(ATMTest, EveryRepresentableSmallAmountCanBeDispensed) {
    for (int hundreds = 0; hundreds <= 3; ++hundreds) {
        for (int fives = 0; fives <= 2; ++fives) {
            for (int thousands = 0; thousands <= 2; ++thousands) {
                for (int amount = 100; amount <= 1000; amount += 100) {
                    bool possible = false;
                    for (int a = 0; a <= hundreds; ++a)
                        for (int b = 0; b <= fives; ++b)
                            for (int c = 0; c <= thousands; ++c)
                                if (a * 100 + b * 500 + c * 1000 == amount) possible = true;
                    ATM sample({hundreds, fives, thousands});
                    sample.insertCard(card);
                    ASSERT_TRUE(sample.login("1234"));
                    if (possible) {
                        auto notes = sample.withdraw(amount);
                        EXPECT_EQ(notes[0] * 100 + notes[1] * 500 + notes[2] * 1000, amount);
                    } else {
                        EXPECT_THROW(sample.withdraw(amount), std::invalid_argument);
                        EXPECT_EQ(sample.getBalance(), 1000);
                    }
                }
            }
        }
    }
}

TEST_F(ATMTest, AdministratorActionsRequireSeparateLogin) {
    EXPECT_THROW(atm.createClient("Alice"), std::logic_error);
    EXPECT_THROW(atm.replenish({1, 0, 0}), std::logic_error);
    EXPECT_THROW(atm.loginAdmin("admin123"), std::logic_error);
    atm.ejectCard();
    EXPECT_FALSE(atm.loginAdmin("wrong"));
    EXPECT_THROW(atm.getAccounts(), std::logic_error);
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    EXPECT_THROW(atm.insertCard(card), std::logic_error);
    atm.logoutAdmin();
    EXPECT_THROW(atm.getClients(), std::logic_error);
}

TEST_F(ATMTest, SeveralClientsAndAccountsAreIndependent) {
    atm.ejectCard();
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    auto alice = atm.createClient("Alice");
    auto bob = atm.createClient("Bob");
    auto a1 = atm.createAccount(alice), a2 = atm.createAccount(alice), b1 = atm.createAccount(bob);
    auto c1 = atm.issueCard(a1, "1111"), c2 = atm.issueCard(a2, "2222"), c3 = atm.issueCard(b1, "3333");
    EXPECT_NE(a1, a2);
    EXPECT_EQ(atm.getAccounts().size(), 4u);
    atm.logoutAdmin();
    atm.insertCard(c1);
    EXPECT_FALSE(atm.login("2222"));
    ASSERT_TRUE(atm.login("1111"));
    EXPECT_EQ(atm.getBalance(), 0);
    atm.deposit({2, 0, 0});
    auto receiptId = atm.getHistory().back().getNumber();
    atm.ejectCard();
    atm.insertCard(c2);
    ASSERT_TRUE(atm.login("2222"));
    EXPECT_EQ(atm.getBalance(), 0);
    EXPECT_TRUE(atm.getHistory().empty());
    EXPECT_THROW(atm.getReceipt(receiptId), std::invalid_argument);
    atm.ejectCard();
    atm.insertCard(c3);
    ASSERT_TRUE(atm.login("3333"));
    EXPECT_EQ(atm.getBalance(), 0);
    atm.ejectCard();
    atm.insertCard(c1);
    ASSERT_TRUE(atm.login("1111"));
    EXPECT_EQ(atm.getBalance(), 200);
    EXPECT_EQ(atm.getHistory().size(), 1u);
}

TEST_F(ATMTest, CardsForSameAccountShareBalanceButHaveIndependentPINBlocks) {
    atm.ejectCard();
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    auto second = atm.issueCard("0001", "5678");
    atm.logoutAdmin();
    atm.insertCard(card);
    for (int i = 0; i < 3; ++i) EXPECT_FALSE(atm.login("bad"));
    EXPECT_TRUE(atm.isBlocked());
    atm.ejectCard();
    atm.insertCard(second);
    ASSERT_TRUE(atm.login("5678"));
    atm.deposit({1, 0, 0});
    EXPECT_EQ(atm.getBalance(), 1100);
    EXPECT_FALSE(atm.isBlocked());
}

TEST_F(ATMTest, ReplenishmentDoesNotCreateAccountMoney) {
    atm.ejectCard();
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    atm.replenish({2, 1, 1});
    EXPECT_EQ(atm.getCash(), 11700);
    EXPECT_THROW(atm.replenish({-1, 0, 0}), std::invalid_argument);
    EXPECT_THROW(atm.replenish({0, 0, 0}), std::invalid_argument);
    EXPECT_THROW(atm.replenish({std::numeric_limits<int>::max(), 0, 0}), std::overflow_error);
    EXPECT_EQ(atm.getCash(), 11700);
    atm.logoutAdmin();
    atm.insertCard(card);
    ASSERT_TRUE(atm.login("1234"));
    EXPECT_EQ(atm.getBalance(), 1000);
    EXPECT_TRUE(atm.getHistory().empty());
}

TEST_F(ATMTest, FailedCreationDoesNotConsumeNumbers) {
    atm.ejectCard();
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    EXPECT_THROW(atm.createClient("   "), std::invalid_argument);
    EXPECT_THROW(atm.createAccount("missing"), std::invalid_argument);
    EXPECT_THROW(atm.issueCard("0001", "abc"), std::invalid_argument);
    EXPECT_EQ(atm.createClient("Alice"), "0002");
    EXPECT_EQ(atm.createAccount("0002"), "0002");
    EXPECT_EQ(atm.issueCard("0002", "0123"), "0002");
}

class StateTest : public ::testing::Test {
protected:
    std::filesystem::path directory, file;
    void SetUp() override {
        const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        directory = std::filesystem::temp_directory_path() / ("atm-test-" + std::to_string(stamp));
        ASSERT_TRUE(std::filesystem::create_directory(directory));
        file = directory / "state.txt";
    }
    void TearDown() override {
        std::error_code error;
        std::filesystem::remove_all(directory, error);
    }
    std::string contents() {
        std::ifstream in(file);
        std::ostringstream out;
        out << in.rdbuf();
        return out.str();
    }
};

TEST_F(StateTest, RestartRestoresAccountsCashHistoryAndCardBlocking) {
    std::string newCard;
    {
        ATM atm({20, 10, 3}, file.string());
        ASSERT_TRUE(atm.loginAdmin("admin123"));
        auto client = atm.createClient("Alice Smith");
        auto account = atm.createAccount(client);
        newCard = atm.issueCard(account, "0123");
        atm.replenish({1, 0, 0});
        atm.logoutAdmin();
        atm.insertCard(newCard);
        ASSERT_TRUE(atm.login("0123"));
        atm.deposit({1, 1, 1});
        atm.withdraw(500);
        EXPECT_EQ(atm.getBalance(), 1100);
        EXPECT_THROW(atm.withdraw(150), std::invalid_argument);
        atm.withdraw(100, false);
        atm.ejectCard();
        atm.insertCard("0001");
        for (int i = 0; i < 3; ++i) EXPECT_FALSE(atm.login("0000"));
    }
    ATM restored({0, 0, 0}, file.string());
    EXPECT_FALSE(restored.hasCard());
    EXPECT_THROW(restored.getAccounts(), std::logic_error);
    restored.insertCard("0001");
    EXPECT_TRUE(restored.isBlocked());
    EXPECT_FALSE(restored.login("1234"));
    restored.ejectCard();
    restored.insertCard(newCard);
    ASSERT_TRUE(restored.login("0123"));
    EXPECT_EQ(restored.getBalance(), 1100);
    EXPECT_EQ(restored.getCash(), 11200);
    ASSERT_EQ(restored.getHistory().size(), 4u);
    EXPECT_EQ(restored.getHistory()[2].getResult(), "Rejected");
    EXPECT_EQ(restored.getHistory()[3].getResult(), "Cancelled");
    auto lastId = restored.getHistory().back().getNumber();
    restored.deposit({1, 0, 0});
    EXPECT_GT(restored.getHistory().back().getNumber(), lastId);
    restored.ejectCard();
    ASSERT_TRUE(restored.loginAdmin("admin123"));
    EXPECT_EQ(restored.getClients().back().getName(), "Alice Smith");
    EXPECT_EQ(restored.createClient("Bob"), "0003");
    EXPECT_EQ(restored.createAccount("0003"), "0003");
    EXPECT_EQ(restored.issueCard("0003", "9999"), "0003");
}

TEST_F(StateTest, ReceiptKeepsOriginalBalanceAndDoesNotContainPIN) {
    ATM atm({20, 10, 3}, file.string());
    atm.insertCard("0001");
    ASSERT_TRUE(atm.login("1234"));
    atm.withdraw(500);
    auto id = atm.getHistory().back().getNumber();
    atm.deposit({1, 0, 0});
    auto receipt = atm.getReceipt(id);
    EXPECT_NE(receipt.find("Balance: 500 RUB"), std::string::npos);
    EXPECT_NE(receipt.find("Card: ****0001"), std::string::npos);
    EXPECT_EQ(receipt.find("1234"), std::string::npos);
    const auto receiptFile = directory / "receipt.txt";
    atm.saveReceipt(id, receiptFile.string());
    std::ifstream in(receiptFile);
    std::ostringstream text;
    text << in.rdbuf();
    EXPECT_EQ(text.str(), receipt);
    EXPECT_THROW(atm.saveReceipt(id, (directory / "missing" / "receipt.txt").string()), std::runtime_error);
    EXPECT_EQ(atm.getBalance(), 600);
    ATM restored({0, 0, 0}, file.string());
    restored.insertCard("0001");
    ASSERT_TRUE(restored.login("1234"));
    EXPECT_EQ(restored.getReceipt(id), receipt);
}

TEST_F(StateTest, WriteFailureRollsBackMoneyHistoryAndCreation) {
    ATM atm({20, 10, 3}, file.string());
    atm.insertCard("0001");
    ASSERT_TRUE(atm.login("1234"));
    const auto original = contents();
    std::filesystem::create_directory(file.string() + ".tmp");
    EXPECT_THROW(atm.deposit({1, 0, 0}), std::runtime_error);
    EXPECT_THROW(atm.withdraw(100), std::runtime_error);
    EXPECT_EQ(atm.getBalance(), 1000);
    EXPECT_EQ(atm.getCash(), 10000);
    EXPECT_TRUE(atm.getHistory().empty());
    EXPECT_EQ(contents(), original);
    atm.ejectCard();
    ASSERT_TRUE(atm.loginAdmin("admin123"));
    EXPECT_THROW(atm.createClient("Alice"), std::runtime_error);
    EXPECT_EQ(atm.getClients().size(), 1u);
}

TEST_F(StateTest, CorruptFileIsNotSilentlyReplacedWithDemoData) {
    std::ofstream(file) << "BROKEN STATE";
    const auto original = contents();
    EXPECT_THROW((ATM({20, 10, 3}, file.string())), std::runtime_error);
    EXPECT_EQ(contents(), original);
}

TEST_F(StateTest, MissingPrimaryRecoversBackup) {
    {
        ATM atm({20, 10, 3}, file.string());
        atm.insertCard("0001");
        ASSERT_TRUE(atm.login("1234"));
        atm.deposit({1, 0, 0});
    }
    std::filesystem::rename(file, file.string() + ".bak");
    ATM restored({0, 0, 0}, file.string());
    restored.insertCard("0001");
    ASSERT_TRUE(restored.login("1234"));
    EXPECT_EQ(restored.getBalance(), 1100);
    EXPECT_EQ(restored.getCash(), 10100);
    EXPECT_TRUE(std::filesystem::exists(file));
}

TEST_F(StateTest, MalformedReferencesAndTruncatedFileAreRejected) {
    { ATM atm({20, 10, 3}, file.string()); }
    const auto original = contents();
    auto bad = original;
    auto pos = bad.find("\"0001\" \"0001\" 1000");
    ASSERT_NE(pos, std::string::npos);
    bad.replace(pos, std::string("\"0001\" \"0001\" 1000").size(), "\"0001\" \"9999\" 1000");
    { std::ofstream out(file); out << bad; }
    EXPECT_THROW((ATM({20, 10, 3}, file.string())), std::exception);
    { std::ofstream out(file); out << original.substr(0, original.size() / 2); }
    EXPECT_THROW((ATM({20, 10, 3}, file.string())), std::exception);
}
