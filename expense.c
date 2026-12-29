#include "tracker.h"

#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Expense Management Module
 * ========================================================================= */

void add_expense(TransactionList *list, const Budget *budget) {
    Transaction txn;
    char amt_str[CURRENCY_BUF_LEN];
    char date_str[16];

    clear_screen_separator();
    print_banner("ADD EXPENSE");
    putchar('\n');

    memset(&txn, 0, sizeof(txn));
    txn.id = 0; /* Auto-assigned unique ID */
    txn.type = TXN_EXPENSE;

    if (!read_non_empty_string("Expense Title (e.g., Lunch, Bus Pass): ",
                               txn.title, sizeof(txn.title))) {
        return;
    }

    if (!read_positive_amount("Amount: ", &txn.amount)) {
        return;
    }

    if (!prompt_expense_category(&txn.category)) {
        return;
    }

    if (!read_date_input("Date (YYYY-MM-DD, Enter for today): ", 1, &txn.date)) {
        return;
    }

    if (!read_optional_string("Description (optional): ",
                              txn.description, sizeof(txn.description))) {
        return;
    }

    if (!add_transaction_record(list, &txn)) {
        printf("\nError: Could not add expense record due to memory error.\n");
        return;
    }

    if (!save_transactions(list, TRANSACTIONS_FILE)) {
        remove_transaction_by_index(list, list->count - 1);
        printf("\nError: Failed to save expense record to file. Changes reverted.\n");
        return;
    }

    format_currency(txn.amount, amt_str, sizeof(amt_str));
    format_date(txn.date, date_str, sizeof(date_str));

    printf("\nSuccess: Expense added!\n");
    printf("  ID       : %d\n", txn.id);
    printf("  Title    : %s\n", txn.title);
    printf("  Category : %s\n", category_to_string(txn.category));
    printf("  Amount   : %s\n", amt_str);
    printf("  Date     : %s\n", date_str);

    /* Immediately check monthly budget if this expense falls in the budgeted month */
    if (budget != NULL && budget->is_set &&
        txn.date.month == budget->month && txn.date.year == budget->year) {
        double spent = 0.0;
        double remaining = 0.0;
        double ratio = 0.0;
        BudgetAlertLevel level = evaluate_budget_status(
            list, budget, budget->month, budget->year,
            &spent, &remaining, &ratio);
        if (level == BUDGET_WARNING || level == BUDGET_EXCEEDED) {
            putchar('\n');
            print_budget_alert_message(level, budget->amount, spent, remaining);
        }
    }
}

void view_expense_records(const TransactionList *list) {
    size_t i;
    int expense_count = 0;
    double total = 0.0;
    char total_str[CURRENCY_BUF_LEN];

    clear_screen_separator();
    print_banner("EXPENSE RECORDS");

    if (list == NULL || list->count == 0) {
        printf("\nNo expense records found.\n");
        return;
    }

    putchar('\n');
    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE) {
            if (expense_count == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            total += list->items[i].amount;
            expense_count++;
        }
    }

    if (expense_count == 0) {
        printf("No expense records found. Use option 3 to add an expense.\n");
        return;
    }

    print_divider('-', 76);
    format_currency(total, total_str, sizeof(total_str));
    printf("Total Expense Records: %d | Total Expenses: %s\n", expense_count, total_str);
}

void delete_expense(TransactionList *list) {
    size_t i;
    int id = 0;
    int idx;
    int expense_count = 0;
    Transaction backup;

    if (list == NULL || list->count == 0) {
        printf("\nNo expense records available to delete.\n");
        return;
    }

    putchar('\n');
    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE) {
            if (expense_count == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            expense_count++;
        }
    }

    if (expense_count == 0) {
        printf("No expense records available to delete.\n");
        return;
    }
    print_divider('-', 76);

    if (!read_int_in_range("Enter Expense ID to delete (or 0 to cancel): ",
                           0, 9999999, &id) || id == 0) {
        printf("Deletion cancelled.\n");
        return;
    }

    idx = find_transaction_index_by_id(list, id);
    if (idx < 0 || list->items[idx].type != TXN_EXPENSE) {
        printf("Error: No expense found with ID %d.\n", id);
        return;
    }

    print_transaction_details(&list->items[idx]);
    if (!read_confirmation("Confirm deletion of this expense? (y/n): ")) {
        printf("Deletion cancelled.\n");
        return;
    }

    backup = list->items[idx];
    if (!remove_transaction_by_index(list, (size_t)idx)) {
        printf("Error: Could not remove expense.\n");
        return;
    }

    if (!save_transactions(list, TRANSACTIONS_FILE)) {
        add_transaction_record(list, &backup);
        printf("Error: Failed to update data file. Expense deletion reverted.\n");
        return;
    }

    printf("\nSuccess: Expense ID %d deleted.\n", id);
}

void search_expenses_by_date(const TransactionList *list) {
    Date target;
    size_t i;
    int matches = 0;
    double total = 0.0;
    char date_str[16];
    char total_str[CURRENCY_BUF_LEN];

    if (list == NULL) {
        return;
    }

    if (!read_date_input("Enter date to search (YYYY-MM-DD, Enter for today): ",
                         1, &target)) {
        return;
    }

    format_date(target, date_str, sizeof(date_str));
    putchar('\n');
    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE &&
            compare_dates(list->items[i].date, target) == 0) {
            if (matches == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            total += list->items[i].amount;
            matches++;
        }
    }

    if (matches == 0) {
        printf("No expenses found on %s.\n", date_str);
        return;
    }

    print_divider('-', 76);
    format_currency(total, total_str, sizeof(total_str));
    printf("Expenses on %s: %d record(s) | Total: %s\n", date_str, matches, total_str);
}

void search_expenses_by_category(const TransactionList *list) {
    ExpenseCategory cat;
    size_t i;
    int matches = 0;
    double total = 0.0;
    char total_str[CURRENCY_BUF_LEN];

    if (list == NULL) {
        return;
    }

    if (!prompt_expense_category(&cat)) {
        return;
    }

    putchar('\n');
    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE &&
            list->items[i].category == cat) {
            if (matches == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            total += list->items[i].amount;
            matches++;
        }
    }

    if (matches == 0) {
        printf("No expenses found in category '%s'.\n", category_to_string(cat));
        return;
    }

    print_divider('-', 76);
    format_currency(total, total_str, sizeof(total_str));
    printf("Category '%s': %d record(s) | Total: %s\n",
           category_to_string(cat), matches, total_str);
}

double calculate_total_expenses(const TransactionList *list) {
    size_t i;
    double total = 0.0;

    if (list == NULL) {
        return 0.0;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE) {
            total += list->items[i].amount;
        }
    }
    return total;
}

double calculate_monthly_expenses(const TransactionList *list, int month, int year) {
    size_t i;
    double total = 0.0;

    if (list == NULL) {
        return 0.0;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_EXPENSE &&
            list->items[i].date.month == month &&
            list->items[i].date.year == year) {
            total += list->items[i].amount;
        }
    }
    return total;
}
