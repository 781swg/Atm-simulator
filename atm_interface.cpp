#include "atm_interface.h"

#include <limits>
#include <stdexcept>

long long ATMInterface::getDepositTotal() const {
    return 100LL * notes[0] + 500LL * notes[1] + 1000LL * notes[2];
}

void ATMInterface::digit(char value) {
    if (screen != Screen::Card && screen != Screen::Pin && screen != Screen::Withdraw) return;
    const std::size_t limit = screen == Screen::Pin ? 4 : (screen == Screen::Card ? 16 : 9);
    if (value >= '0' && value <= '9' && input.size() < limit) {
        input += value;
        message.clear();
    }
}

void ATMInterface::backspace() {
    if (screen != Screen::Card && screen != Screen::Pin && screen != Screen::Withdraw) return;
    if (!input.empty()) input.pop_back();
}

void ATMInterface::clear() {
    if (screen == Screen::Card || screen == Screen::Pin || screen == Screen::Withdraw) input.clear();
}

void ATMInterface::submit() {
    try {
        if (screen == Screen::Card) {
            if (input.empty()) throw std::invalid_argument("Enter a card number");
            atm.insertCard(input);
            screen = atm.isBlocked() ? Screen::Blocked : Screen::Pin;
            input.clear();
            message.clear();
        } else if (screen == Screen::Pin) {
            if (input.size() != 4) throw std::invalid_argument("Enter four digits");
            bool accepted = atm.login(input);
            input.clear();
            if (accepted) {
                screen = Screen::Menu;
                message.clear();
            } else if (atm.isBlocked()) {
                screen = Screen::Blocked;
            } else {
                message = "Wrong PIN";
            }
        } else if (screen == Screen::Withdraw) {
            if (input.empty()) throw std::invalid_argument("Enter an amount");
            long long value = std::stoll(input);
            if (value <= 0 || value > std::numeric_limits<int>::max()) {
                throw std::invalid_argument("Enter a positive amount");
            }
            amount = static_cast<int>(value);
            message.clear();
            screen = Screen::ConfirmWithdraw;
        } else if (screen == Screen::Deposit) {
            if (getDepositTotal() <= 0) throw std::invalid_argument("Select at least one note");
            message.clear();
            screen = Screen::ConfirmDeposit;
        } else if (screen == Screen::ConfirmDeposit || screen == Screen::ConfirmWithdraw) {
            confirmOperation(true);
        }
    } catch (const std::exception& error) {
        message = error.what();
    }
}

void ATMInterface::openBalance() {
    if (screen != Screen::Menu) return;
    screen = Screen::Balance;
}

void ATMInterface::openDeposit() {
    if (screen != Screen::Menu) return;
    notes = {};
    message.clear();
    screen = Screen::Deposit;
}

void ATMInterface::openWithdraw() {
    if (screen != Screen::Menu) return;
    input.clear();
    message.clear();
    screen = Screen::Withdraw;
}

void ATMInterface::changeNotes(int index, int delta) {
    if (screen != Screen::Deposit || index < 0 || index >= 3 || (delta != 1 && delta != -1)) return;
    if (notes[index] + delta >= 0 && notes[index] + delta <= 9999) notes[index] += delta;
    message.clear();
}

void ATMInterface::confirmOperation(bool confirmed) {
    if (screen != Screen::ConfirmDeposit && screen != Screen::ConfirmWithdraw) return;
    details.clear();
    try {
        if (screen == Screen::ConfirmDeposit) {
            atm.deposit(notes, confirmed);
            message = confirmed ? "Deposit completed" : "Cancelled. Notes returned";
        } else {
            auto issued = atm.withdraw(amount, confirmed);
            message = confirmed ? "Withdrawal completed" : "Operation cancelled";
            if (confirmed) details = "100 X " + std::to_string(issued[0]) + "   500 X " +
                std::to_string(issued[1]) + "   1000 X " + std::to_string(issued[2]);
        }
    } catch (const std::exception& error) {
        message = error.what();
    }
    input.clear();
    screen = Screen::Message;
}

void ATMInterface::returnCard() {
    atm.ejectCard();
    screen = Screen::Card;
    input.clear();
    message.clear();
    details.clear();
    notes = {};
    amount = 0;
}

void ATMInterface::back() {
    if (screen == Screen::ConfirmDeposit || screen == Screen::ConfirmWithdraw) {
        confirmOperation(false);
    } else if (screen == Screen::Pin || screen == Screen::Blocked || screen == Screen::Menu) {
        returnCard();
    } else if (screen != Screen::Card) {
        screen = Screen::Menu;
        input.clear();
        message.clear();
    }
}
