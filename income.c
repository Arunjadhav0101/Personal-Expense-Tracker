#include "tracker.h"

#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Income Management Module
 * ========================================================================= */

void add_income(TransactionList *list) {
    Transaction txn;
    char amt_str[CURRENCY_BUF_LEN];
    char date_str[16];

    clear_screen_separator();
    print_banner("ADD INCOME");
    putchar('\n');

    memset(&txn, 0, sizeof(txn));
    txn.id = 0; /* Auto-assigned unique ID */
    txn.type = TXN_INCOME;
    txn.category = CAT_OTHER;

    if (!read_non_empty_string("Income Source (e.g., Salary, Freelance): ",
                               txn.title, sizeof(txn.title))) {
        return;
    }

    if (!read_positive_amount("Amount: ", &txn.amount)) {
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
        printf("\nError: Could not add income record due to memory error.\n");
        return;
    }

    if (!save_transactions(list, TRANSACTIONS_FILE)) {
        /* Roll back last appended item if file write failed */
        remove_transaction_by_index(list, list->count - 1);
        printf("\nError: Failed to save income record to file. Changes reverted.\n");
        return;
    }

    format_currency(txn.amount, amt_str, sizeof(amt_str));
    format_date(txn.date, date_str, sizeof(date_str));

    printf("\nSuccess: Income added!\n");
    printf("  ID     : %d\n", txn.id);
    printf("  Source : %s\n", txn.title);
    printf("  Amount : %s\n", amt_str);
    printf("  Date   : %s\n", date_str);
}

void view_income_records(const TransactionList *list) {
    size_t i;
    int income_count = 0;
    double total = 0.0;
    char total_str[CURRENCY_BUF_LEN];

    clear_screen_separator();
    print_banner("INCOME RECORDS");

    if (list == NULL || list->count == 0) {
        printf("\nNo income records found.\n");
        return;
    }

    putchar('\n');
    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_INCOME) {
            if (income_count == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            total += list->items[i].amount;
            income_count++;
        }
    }

    if (income_count == 0) {
        printf("No income records found. Use option 2 to add income.\n");
        return;
    }

    print_divider('-', 76);
    format_currency(total, total_str, sizeof(total_str));
    printf("Total Income Records: %d | Total Income: %s\n", income_count, total_str);
}

double calculate_total_income(const TransactionList *list) {
    size_t i;
    double total = 0.0;

    if (list == NULL) {
        return 0.0;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_INCOME) {
            total += list->items[i].amount;
        }
    }
    return total;
}

double calculate_monthly_income(const TransactionList *list, int month, int year) {
    size_t i;
    double total = 0.0;

    if (list == NULL) {
        return 0.0;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].type == TXN_INCOME &&
            list->items[i].date.month == month &&
            list->items[i].date.year == year) {
            total += list->items[i].amount;
        }
    }
    return total;
}
