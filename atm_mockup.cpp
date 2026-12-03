#include <SDL.h>
#include "atm_interface.h"

#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <cctype>

const SDL_Color dark = {28, 55, 45, 255};
const SDL_Color green = {44, 143, 78, 255};
const SDL_Color light = {231, 241, 230, 255};

void rectangle(SDL_Renderer* renderer, int x, int y, int w, int h, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
    SDL_Rect area = {x, y, w, h};
    SDL_RenderFillRect(renderer, &area);
}

// Маленький растровый шрифт: каждая буква состоит из сетки 5 на 7 пикселей.
void text(SDL_Renderer* renderer, const std::string& value, int x, int y,
          int scale, SDL_Color color) {
    static const unsigned char font[36][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
        {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,14}, {17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14}, {7,2,2,2,18,18,12},
        {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
        {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
        {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
    };
    for (char letter : value) {
        letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        if (letter == '*') {
            rectangle(renderer, x + scale, y + 2 * scale, 3 * scale, 3 * scale, color);
        } else if (letter == '-') {
            rectangle(renderer, x, y + 3 * scale, 5 * scale, scale, color);
        } else if (letter == '.') {
            rectangle(renderer, x + 2 * scale, y + 6 * scale, scale, scale, color);
        }
        int index = -1;
        if (letter >= 'A' && letter <= 'Z') index = letter - 'A';
        if (letter >= '0' && letter <= '9') index = letter - '0' + 26;
        if (index >= 0) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (font[index][row] & (1 << (4 - col))) {
                        rectangle(renderer, x + col * scale, y + row * scale,
                                  scale, scale, color);
                    }
                }
            }
        }
        x += 6 * scale;
    }
}

enum class Action { Digit, Clear, Submit, Back, ReturnCard, Balance, Deposit, Withdraw, AddNote, RemoveNote };
struct Button {
    SDL_Rect area;
    Action action;
    int value;
};

void wrappedText(SDL_Renderer* renderer, std::string value, int x, int y, int width, SDL_Color color) {
    for (int line = 0; !value.empty() && line < 3; ++line) {
        std::size_t end = static_cast<std::size_t>(width);
        if (value.size() <= end) end = value.size();
        else {
            auto space = value.rfind(' ', end);
            if (space != std::string::npos && space > 0) end = space;
        }
        text(renderer, value.substr(0, end), x, y + line * 14, 1, color);
        value.erase(0, end);
        while (!value.empty() && value.front() == ' ') value.erase(0, 1);
    }
}

void drawATM(SDL_Renderer* renderer, const ATMInterface& ui, std::vector<Button>& buttons) {
    using Screen = ATMInterface::Screen;
    buttons.clear();
    const SDL_Color paper = {242, 245, 240, 255};
    const SDL_Color red = {158, 48, 48, 255};
    rectangle(renderer, 0, 0, 800, 720, paper);
    rectangle(renderer, 118, 44, 576, 528, dark);
    rectangle(renderer, 106, 32, 576, 528, {205, 216, 206, 255});
    rectangle(renderer, 106, 32, 576, 52, green);
    rectangle(renderer, 130, 106, 528, 320, dark);
    rectangle(renderer, 138, 114, 512, 304, light);

    auto button = [&](int x, int y, int w, int h, const std::string& label, Action action, int value = 0) {
        rectangle(renderer, x + 2, y + 2, w, h, dark);
        rectangle(renderer, x, y, w, h, green);
        const int scale = label.size() * 12 + 12 <= static_cast<std::size_t>(w) ? 2 : 1;
        text(renderer, label, x + (w - static_cast<int>(label.size()) * 6 * scale) / 2,
             y + (h - 7 * scale) / 2, scale, light);
        buttons.push_back({{x, y, w, h}, action, value});
    };
    const Screen screen = ui.getScreen();
    const bool entry = screen == Screen::Card || screen == Screen::Pin || screen == Screen::Withdraw;
    if (entry) {
        std::string heading = screen == Screen::Card ? "INSERT CARD" : (screen == Screen::Pin ? "ENTER PIN" : "WITHDRAW");
        text(renderer, heading, 154, 134, 2, dark);
        text(renderer, screen == Screen::Card ? "CARD NUMBER" : (screen == Screen::Pin ? "FOUR DIGITS" : "AMOUNT IN RUB"), 154, 174, 1, dark);
        rectangle(renderer, 154, 194, 268, 42, dark);
        rectangle(renderer, 157, 197, 262, 36, paper);
        const std::string shown = screen == Screen::Pin ? std::string(ui.getInput().size(), '*') : ui.getInput();
        text(renderer, shown.empty() ? "-" : shown, 168, 208, 2, dark);
        if (screen == Screen::Card) text(renderer, "DEMO CARD 0001", 154, 254, 1, dark);
        if (screen == Screen::Pin) text(renderer, "ATTEMPTS LEFT " + std::to_string(ui.getRemainingAttempts()), 154, 254, 1, dark);
        if (screen == Screen::Withdraw) text(renderer, "NOTES 100 500 1000 RUB", 154, 254, 1, dark);
        text(renderer, "KEYBOARD OR KEYPAD", 154, 276, 1, dark);
        for (int i = 0; i < 9; ++i) {
            button(460 + (i % 3) * 56, 176 + (i / 3) * 42, 48, 34, std::to_string(i + 1), Action::Digit, i + 1);
        }
        button(460, 302, 48, 34, "CLR", Action::Clear);
        button(516, 302, 48, 34, "0", Action::Digit, 0);
        button(572, 302, 48, 34, "OK", Action::Submit);
        if (screen != Screen::Card) button(154, 330, 120, 34, "CANCEL", Action::Back);
        button(290, 330, 132, 34, screen == Screen::Card ? "INSERT" : "CONTINUE", Action::Submit);
        wrappedText(renderer, ui.getMessage(), 154, 380, 78, red);
    } else if (screen == Screen::Menu) {
        text(renderer, "SELECT AN OPERATION", 154, 136, 2, dark);
        button(154, 192, 224, 56, "BALANCE", Action::Balance);
        button(398, 192, 224, 56, "WITHDRAW", Action::Withdraw);
        button(154, 270, 224, 56, "DEPOSIT", Action::Deposit);
        button(398, 270, 224, 56, "RETURN CARD", Action::ReturnCard);
    } else if (screen == Screen::Balance) {
        text(renderer, "YOUR BALANCE", 154, 136, 2, dark);
        text(renderer, std::to_string(ui.getBalance()) + " RUB", 154, 202, 3, dark);
        button(154, 320, 224, 42, "BACK", Action::Back);
        button(398, 320, 224, 42, "RETURN CARD", Action::ReturnCard);
    } else if (screen == Screen::Deposit) {
        text(renderer, "SELECT NOTES", 154, 134, 2, dark);
        const int denominations[] = {100, 500, 1000};
        for (int i = 0; i < 3; ++i) {
            const int y = 178 + i * 44;
            text(renderer, std::to_string(denominations[i]) + " RUB X " + std::to_string(ui.getNotes()[i]), 154, y + 10, 2, dark);
            button(460, y, 72, 32, "-", Action::RemoveNote, i);
            button(548, y, 72, 32, "ADD", Action::AddNote, i);
        }
        text(renderer, "TOTAL " + std::to_string(ui.getDepositTotal()) + " RUB", 154, 316, 2, dark);
        button(154, 352, 224, 36, "CANCEL", Action::Back);
        button(398, 352, 224, 36, "CONTINUE", Action::Submit);
        wrappedText(renderer, ui.getMessage(), 154, 400, 78, red);
    } else if (screen == Screen::ConfirmDeposit || screen == Screen::ConfirmWithdraw) {
        text(renderer, screen == Screen::ConfirmDeposit ? "CONFIRM DEPOSIT" : "CONFIRM WITHDRAWAL", 154, 136, 2, dark);
        const auto amount = screen == Screen::ConfirmDeposit ? ui.getDepositTotal() : ui.getAmount();
        text(renderer, std::to_string(amount) + " RUB", 154, 202, 3, dark);
        text(renderer, "MONEY CHANGES ONLY AFTER CONFIRM", 154, 262, 1, dark);
        button(154, 320, 224, 42, "CANCEL", Action::Back);
        button(398, 320, 224, 42, "CONFIRM", Action::Submit);
    } else if (screen == Screen::Message) {
        text(renderer, "OPERATION RESULT", 154, 136, 2, dark);
        wrappedText(renderer, ui.getMessage(), 154, 194, 76, dark);
        text(renderer, ui.getDetails(), 154, 250, 1, dark);
        text(renderer, "BALANCE " + std::to_string(ui.getBalance()) + " RUB", 154, 284, 2, dark);
        button(154, 340, 224, 40, "MENU", Action::Back);
        button(398, 340, 224, 40, "RETURN CARD", Action::ReturnCard);
    } else if (screen == Screen::Blocked) {
        text(renderer, "CARD BLOCKED", 154, 136, 3, red);
        wrappedText(renderer, "THREE INCORRECT PIN ATTEMPTS. OTHER CARDS CAN STILL BE USED.", 154, 206, 68, dark);
        button(154, 320, 468, 42, "RETURN CARD", Action::ReturnCard);
    }

    text(renderer, "CARD", 134, 460, 1, dark);
    rectangle(renderer, 218, 444, 440, 26, green);
    rectangle(renderer, 230, 454, 416, 6, dark);
    text(renderer, "CASH", 134, 512, 1, dark);
    rectangle(renderer, 218, 490, 440, 44, dark);
    rectangle(renderer, 230, 498, 416, 6, {128, 148, 130, 255});

    const SDL_Color colors[] = {{193, 188, 153, 255}, {192, 174, 198, 255}, {157, 192, 178, 255}};
    const std::string labels[] = {"100", "500", "1000"};
    for (int i = 0; i < 3; ++i) {
        const int x = 168 + i * 160;
        rectangle(renderer, x + 4, 612, 140, 70, dark);
        rectangle(renderer, x, 608, 140, 70, colors[i]);
        rectangle(renderer, x + 6, 614, 128, 58, light);
        rectangle(renderer, x + 10, 618, 120, 50, colors[i]);
        text(renderer, labels[i], x + 20, 628, 3, dark);
        text(renderer, "RUB", x + 82, 652, 1, dark);
        if (screen == Screen::Deposit) buttons.push_back({{x, 608, 140, 70}, Action::AddNote, i});
    }
    if (screen == Screen::Deposit) text(renderer, "CLICK A NOTE TO ADD IT", 266, 584, 1, dark);
}

void activate(ATMInterface& ui, const Button& button) {
    switch (button.action) {
        case Action::Digit: ui.digit(static_cast<char>('0' + button.value)); break;
        case Action::Clear: ui.clear(); break;
        case Action::Submit: ui.submit(); break;
        case Action::Back: ui.back(); break;
        case Action::ReturnCard: ui.returnCard(); break;
        case Action::Balance: ui.openBalance(); break;
        case Action::Deposit: ui.openDeposit(); break;
        case Action::Withdraw: ui.openWithdraw(); break;
        case Action::AddNote: ui.changeNotes(button.value, 1); break;
        case Action::RemoveNote: ui.changeNotes(button.value, -1); break;
    }
}

int main(int argc, char** argv) {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    int result = 0;
    try {
        const auto path = argc > 1 ? std::filesystem::absolute(argv[1]) :
            std::filesystem::absolute(argv[0]).parent_path() / "data" / "atm_state.txt";
        ATM atm({20, 10, 3}, path.string());
        ATMInterface ui(atm);
        if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(SDL_GetError());
        window = SDL_CreateWindow("Симулятор банкомата", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  800, 720, SDL_WINDOW_SHOWN);
        if (!window) throw std::runtime_error(SDL_GetError());
        renderer = SDL_CreateRenderer(window, -1, 0);
        if (!renderer) throw std::runtime_error(SDL_GetError());
        SDL_RenderSetLogicalSize(renderer, 800, 720);
        SDL_StartTextInput();
        std::vector<Button> buttons;
        bool running = true;
        while (running) {
            drawATM(renderer, ui, buttons);
            SDL_RenderPresent(renderer);
            SDL_Event event;
            if (!SDL_WaitEvent(&event)) throw std::runtime_error(SDL_GetError());
            if (event.type == SDL_QUIT) running = false;
            else if (event.type == SDL_TEXTINPUT) {
                for (char value : std::string(event.text.text)) ui.digit(value);
            } else if (event.type == SDL_KEYDOWN) {
                if ((event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) && !event.key.repeat) ui.submit();
                else if (event.key.keysym.sym == SDLK_BACKSPACE) ui.backspace();
                else if (event.key.keysym.sym == SDLK_ESCAPE && !event.key.repeat) ui.back();
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                SDL_Point point{event.button.x, event.button.y};
                for (const auto& button : buttons) {
                    if (SDL_PointInRect(&point, &button.area)) { activate(ui, button); break; }
                }
            }
        }
        ui.returnCard();
    } catch (const std::exception& error) {
        std::cerr << "Cannot run ATM interface: " << error.what() << '\n';
        result = 1;
    }
    SDL_StopTextInput();
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
