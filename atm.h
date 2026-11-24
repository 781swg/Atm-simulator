#pragma once

#include "bank.h"
#include "cash_cassette.h"
#include <array>

class ATM {
private:
    Bank bank;
    std::array<CashCassette, 3> cassettes;
    std::string currentCard;
    bool authenticated = false;
    bool administrator = false;
    std::string stateFile;

    void requireLogin() const;
    void requireAdmin() const;
    int cashTotal() const;
    Account& activeAccount();
    const Account& activeAccount() const;
    std::array<int, 3> selectNotes(int amount) const;
    void saveState() const;
    void commit(ATM updated);

public:
    explicit ATM(const std::array<int, 3>& counts = {20, 10, 3}, const std::string& stateFile = "");
    void insertCard(const Card& card);
    void insertCard(const std::string& number);
    void ejectCard();
    bool hasCard() const;
    bool login(const std::string& pin);
    void logout();
    int getBalance() const;
    int getCash() const;
    int getRemainingAttempts() const;
    bool isBlocked() const;
    const std::array<CashCassette, 3>& getCassettes() const;
    const std::vector<Operation>& getHistory() const;
    void deposit(const std::array<int, 3>& counts, bool confirmed = true);
    std::array<int, 3> withdraw(int amount, bool confirmed = true);
    std::string getReceipt(unsigned long long operationNumber) const;
    void saveReceipt(unsigned long long operationNumber, const std::string& path) const;

    bool loginAdmin(const std::string& password);
    void logoutAdmin();
    const std::vector<Client>& getClients() const;
    const std::vector<Account>& getAccounts() const;
    const std::vector<Card>& getCards() const;
    std::string createClient(const std::string& name);
    std::string createAccount(const std::string& clientNumber);
    std::string issueCard(const std::string& accountNumber, const std::string& pin);
    void replenish(const std::array<int, 3>& counts);
};
