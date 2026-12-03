#pragma once

#include "atm.h"

// Состояния экранов. Проверки денег и PIN остаются в ATM.
class ATMInterface {
public:
    enum class Screen { Card, Pin, Menu, Balance, Deposit, Withdraw,
                        ConfirmDeposit, ConfirmWithdraw, Message, Blocked };

private:
    ATM& atm;
    Screen screen = Screen::Card;
    std::string input;
    std::string message;
    std::string details;
    std::array<int, 3> notes{};
    int amount = 0;

public:
    explicit ATMInterface(ATM& atm) : atm(atm) {}
    Screen getScreen() const { return screen; }
    const std::string& getInput() const { return input; }
    const std::string& getMessage() const { return message; }
    const std::string& getDetails() const { return details; }
    const std::array<int, 3>& getNotes() const { return notes; }
    long long getDepositTotal() const;
    int getAmount() const { return amount; }
    int getBalance() const { return atm.getBalance(); }
    int getRemainingAttempts() const { return atm.getRemainingAttempts(); }

    void digit(char value);
    void backspace();
    void clear();
    void submit();
    void openBalance();
    void openDeposit();
    void openWithdraw();
    void changeNotes(int index, int delta);
    void confirmOperation(bool confirmed);
    void back();
    void returnCard();
};
