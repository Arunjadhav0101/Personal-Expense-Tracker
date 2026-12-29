# Personal Expense Tracker (C Language)

A modular, console-based **Personal Expense Tracker** built in pure **C (C11 standard)** using standard C libraries and persistent binary file storage. Designed as a clean, beginner-friendly MCA academic project and GitHub portfolio application.

---

## Project Introduction

Managing personal finances manually can be tedious and error-prone. This application provides an interactive command-line interface to record income and expenses, organize spending into predefined categories, generate monthly financial summaries, and track monthly budgets with automatic threshold alerts.

## Objectives

- Record and manage personal income and expense transactions with unique IDs.
- Categorize expenses across eight practical everyday categories.
- Persist all transaction records and budget settings permanently across sessions using binary `.dat` files.
- Generate accurate monthly reports, category-wise breakdowns, and real-time financial dashboards.
- Enforce strong input validation and graceful error handling to prevent crashes or corrupt data.
- Demonstrate core C programming concepts using clean modular design.

## Features

### Income Management
- Add income records with source, amount, date, and optional description.
- View all income transactions in an aligned tabular format.
- Automatically calculate total overall and monthly income.

### Expense Management
- Add expenses with title, amount, category selection, date, and optional description.
- Choose from 8 predefined categories: **Food, Transportation, Shopping, Education, Healthcare, Entertainment, Bills, Other**.
- View all expense records with running totals.
- Search expenses by specific date or category.
- Delete expense records with confirmation.

### Transaction Management
- Automatically assigns unique, non-duplicate transaction IDs (persisted even after deletions).
- View all income and expense records together with summary totals.
- Search transactions by ID, date, category, or keyword (title/description).
- Delete any transaction with confirmation and automatic disk persistence.
- Safe atomic-style temporary-file writes (`*.tmp` → replace) protect data integrity.

### Monthly Reports & Analytics
- Generate reports for any month/year (`YYYY-MM`, defaulting to the current month):
  - Total monthly income and expenses
  - Monthly savings and savings percentage
  - Highest expense with title, category, and date
  - Transaction count breakdown (income vs. expenses)
  - Category-wise spending distribution with percentage shares and ASCII progress bars
  - Budget comparison (when a budget is set for that month)
- Standalone **Category-wise Spending** view (all-time or specific month).

### Budget Management
- Set a monthly budget amount for any target month/year.
- View total spent, remaining budget, and usage progress bar.
- Automatic **`[WARNING]`** when spending reaches **80%** or more of the budget.
- Automatic **`[ALERT]`** when spending **exceeds 100%** of the budget.
- Real-time budget alerts triggered immediately after adding an expense and displayed on the Dashboard.

### Financial Dashboard
- Displays live totals calculated directly from stored transactions:
  - Total Income
  - Total Expenses
  - Current Balance
  - Monthly Budget & Budget Remaining
  - Total record count and active budget alerts

### Input Validation & Error Handling
- Rejects negative, zero, non-numeric, `NaN`, or `Inf` amounts.
- Strictly validates calendar dates (`YYYY-MM-DD`) including leap years.
- Rejects empty or whitespace-only titles/sources.
- Safely handles oversized input lines, invalid menu selections, and `EOF`.
- Gracefully handles missing or empty (0-byte) data files on first run.
- Validates binary file headers and checks all `fopen`/`fread`/`fwrite`/`fclose` operations.
- Prevents duplicate transaction IDs both at runtime and during file load.

## Technologies Used

- **Language:** C (C11 standard)
- **Compiler:** GCC (`-std=c11 -Wall -Wextra -Wpedantic`)
- **Build Tool:** Make (`Makefile`)
- **Storage:** Standard C binary file handling (`.dat` files)
- **Libraries:** Standard C library headers (`stdio.h`, `stdlib.h`, `string.h`, `ctype.h`, `errno.h`, `math.h`, `stdint.h`, `time.h`) plus minimal platform headers for UTF-8 console output and `data/` directory creation (`windows.h`/`direct.h` on Windows, `sys/stat.h` on Linux).
- **Platforms:** Windows and Linux compatible.
- **Editor:** VS Code (recommended).

## Folder Structure

```text
Personal-Expense-Tracker/
│
├── main.c              # Entry point, menu loop, dashboard, input/date/currency helpers
├── income.c            # Income creation, listing, and total/monthly calculations
├── expense.c           # Expense creation, listing, search, deletion, and totals
├── transaction.c       # Dynamic array list, binary persistence, tables, search & delete menus
├── reports.c           # Monthly summary report and category-wise breakdown with ASCII bars
├── budget.c            # Budget persistence, configuration, status check, and 80%/100% alerts
│
├── include/
│   └── tracker.h       # Shared constants, enums, structs, and all function declarations
│
├── data/
│   ├── transactions.dat # Persistent binary store for transaction records
│   └── budget.dat       # Persistent binary store for monthly budget settings
│
├── web/
│   ├── index.html       # Standalone responsive HTML5 web interface
│   ├── styles.css       # Light/Dark themed CSS layout and charts
│   └── app.js           # Client-side logic (localStorage, CSV export, alerts)
│
├── README.md           # Project documentation
└── Makefile            # Build automation for Windows and Linux
```

## Optional Web UI (HTML / CSS / JS)

A standalone browser interface is included in `web/` that mirrors the C application's categories, Indian currency formatting (`₹` / `Rs.`), validation rules, and 80%/100% budget alerts.

Open `web/index.html` directly in any browser (no server or build step required). Data in the Web UI is stored separately in the browser's `localStorage` and supports CSV export, dark mode, donut/bar charts, and print-friendly monthly reports.

## Installation Instructions

### Prerequisites

#### Windows
1. Install **GCC** via [MSYS2](https://www.msys2.org/) (recommended) or [WinLibs MinGW-w64](https://winlibs.com/).
2. Add the compiler's `bin` directory (e.g., `C:\msys64\ucrt64\bin`) to your system `PATH`.
3. Verify installation in PowerShell or Command Prompt:
   ```bash
   gcc --version
   ```
   *(Optional)* Install `make` via MSYS2 (`pacman -S make`) or use `mingw32-make`.

#### Linux (Ubuntu / Debian)
```bash
sudo apt update
sudo apt install build-essential
gcc --version
```

#### VS Code (Optional)
Install the **C/C++** extension (`ms-vscode.cpptools`) and open the `Personal-Expense-Tracker` folder in VS Code.

## Compilation Commands

Open a terminal inside the `Personal-Expense-Tracker/` directory.

### Using GCC directly (Windows & Linux)
```bash
gcc -std=c11 -Wall -Wextra -Iinclude *.c -o expense_tracker -lm
```
*(On Windows MinGW, `-lm` is optional and GCC outputs `expense_tracker.exe`.)*

### Using Makefile
```bash
# Compile
make

# Compile and run
make run

# Rebuild from scratch
make rebuild

# Remove compiled artifacts
make clean
```

## Execution Commands

### Windows (PowerShell / CMD)
```powershell
.\expense_tracker.exe
```

### Linux / macOS
```bash
./expense_tracker
```

> **Currency Display Note:** The application displays amounts in Indian Rupees (`₹`) using UTF-8 and Indian comma grouping (e.g., `₹1,25,000`). If your terminal does not support UTF-8, set `TRACKER_ASCII=1` before running to switch cleanly to `Rs.`:
> - Windows PowerShell: `$env:TRACKER_ASCII=1; .\expense_tracker.exe`
> - Linux: `TRACKER_ASCII=1 ./expense_tracker`

## Screenshots / Sample Output

### Financial Dashboard
```text
========================================
       PERSONAL EXPENSE TRACKER
========================================

Total Income       : ₹25,000
Total Expenses     : ₹12,000
Current Balance    : ₹13,000
Monthly Budget     : ₹15,000 (December 2026)
Budget Remaining   : ₹3,000

[WARNING] You have used 80.0% of your monthly budget! (₹3,000 remaining)

========================================
Total Records      : 4
```

### Main Menu
```text
========================================
       PERSONAL EXPENSE TRACKER
========================================

1. Dashboard
2. Add Income
3. Add Expense
4. View All Transactions
5. View Income Records
6. View Expense Records
7. Search Transaction
8. Delete Transaction
9. Monthly Report
10. Category-wise Spending
11. Set Monthly Budget
12. Check Budget Status
0. Exit

========================================
Enter your choice:
```

### Transaction Table
```text
----------------------------------------------------------------------------
ID   | TYPE | CATEGORY       | AMOUNT        | DATE       | TITLE
----------------------------------------------------------------------------
1    | EXP  | FOOD           | ₹500          | 2026-12-23 | Lunch
2    | INC  | SALARY         | ₹25,000       | 2026-12-23 | Salary
----------------------------------------------------------------------------
```

*(Replace or add terminal screenshots in a `docs/` folder if required for project submission.)*

## Testing Checklist

- Add multiple income and expense transactions across different categories and dates.
- Verify Indian currency formatting and table alignment.
- Test invalid inputs: negative/zero amounts, non-numeric entries, invalid dates (`2026-02-30`), empty titles, out-of-range menu numbers.
- Confirm unique transaction IDs do not duplicate even after deleting records.
- Search transactions by ID, date, category, and keyword.
- Check monthly reports for total income, expenses, savings, highest expense, and category percentages.
- Set a monthly budget and verify `[WARNING]` at 80% and `[ALERT]` above 100%.
- Exit the program, restart it, and verify all transactions and budget settings persist from `data/transactions.dat` and `data/budget.dat`.

## Future Enhancements

- Export monthly reports and transactions to CSV format.
- Edit/update existing transactions without deleting and re-adding.
- Recurring income and bill reminders (e.g., rent, subscriptions).
- Multi-month comparison charts and yearly financial summary.
- Category-specific sub-budgets and savings goals.
- Optional PIN/password lock for personal privacy.

## License

This project is open-source and intended for educational and portfolio use.
