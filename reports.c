#include "tracker.h"

#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Reports & Category Analytics Module
 * ========================================================================= */

void print_progress_bar(double ratio, int width) {
    int filled;
    int i;

    if (ratio < 0.0) {
        ratio = 0.0;
    }
    if (ratio > 1.0) {
        ratio = 1.0;
    }

    filled = (int)(ratio * width + 0.5);
    putchar('[');
    for (i = 0; i < width; i++) {
        putchar((i < filled) ? '#' : '-');
    }
    putchar(']');
}

void calculate_monthly_summary(const TransactionList *list,
                               int month,
                               int year,
                               MonthlySummary *summary) {
    size_t i;

    if (summary == NULL) {
        return;
    }

    memset(summary, 0, sizeof(*summary));
    summary->month = month;
    summary->year = year;

    if (list == NULL) {
        return;
    }

    for (i = 0; i < list->count; i++) {
        const Transaction *txn = &list->items[i];

        if (txn->date.month != month || txn->date.year != year) {
            continue;
        }

        if (txn->type == TXN_INCOME) {
            summary->total_income += txn->amount;
            summary->income_count++;
        } else {
            int cat_idx = (int)txn->category - 1;
            if (cat_idx < 0 || cat_idx >= CAT_COUNT) {
                cat_idx = CAT_OTHER - 1;
            }
            summary->total_expense += txn->amount;
            summary->expense_count++;
            summary->category_totals[cat_idx] += txn->amount;

            if (!summary->has_highest_expense ||
                txn->amount > summary->highest_expense.amount) {
                summary->has_highest_expense = 1;
                summary->highest_expense = *txn;
            }
        }
    }

    summary->savings = summary->total_income - summary->total_expense;
}

void print_category_breakdown(const double category_totals[CAT_COUNT], double total_expense) {
    int i;

    print_divider('-', 68);
    printf("%-16s | %-13s | %-8s | %s\n", "CATEGORY", "SPENT", "SHARE", "DISTRIBUTION");
    print_divider('-', 68);

    for (i = 0; i < CAT_COUNT; i++) {
        char amt_str[CURRENCY_BUF_LEN];
        double ratio = (total_expense > 0.0) ? (category_totals[i] / total_expense) : 0.0;

        format_currency(category_totals[i], amt_str, sizeof(amt_str));
        printf("%-16s | ", category_to_string((ExpenseCategory)(i + 1)));
        print_utf8_padded(amt_str, 13);
        printf(" | %6.1f%%  | ", ratio * 100.0);
        print_progress_bar(ratio, 20);
        putchar('\n');
    }

    print_divider('-', 68);
}

void display_monthly_report(const TransactionList *list, const Budget *budget) {
    int month = 0;
    int year = 0;
    MonthlySummary summary;
    char inc_str[CURRENCY_BUF_LEN];
    char exp_str[CURRENCY_BUF_LEN];
    char sav_str[CURRENCY_BUF_LEN];
    char title[64];

    clear_screen_separator();
    print_banner("MONTHLY REPORT");
    putchar('\n');

    if (!read_month_year_input("Enter month (YYYY-MM, Enter for current month): ",
                               1, &month, &year)) {
        return;
    }

    calculate_monthly_summary(list, month, year, &summary);

    snprintf(title, sizeof(title), "REPORT: %s %d", month_name(month), year);
    putchar('\n');
    print_banner(title);

    if (summary.income_count == 0 && summary.expense_count == 0) {
        printf("\nNo transactions recorded for %s %d.\n", month_name(month), year);
        return;
    }

    format_currency(summary.total_income, inc_str, sizeof(inc_str));
    format_currency(summary.total_expense, exp_str, sizeof(exp_str));
    format_currency(summary.savings, sav_str, sizeof(sav_str));

    putchar('\n');
    printf("Total Monthly Income   : %s\n", inc_str);
    printf("Total Monthly Expenses : %s\n", exp_str);
    printf("Monthly Savings        : %s", sav_str);
    if (summary.total_income > 0.0) {
        printf(" (%.1f%% of income)", (summary.savings / summary.total_income) * 100.0);
    }
    putchar('\n');

    printf("Transaction Count      : %d (Income: %d, Expenses: %d)\n",
           summary.income_count + summary.expense_count,
           summary.income_count,
           summary.expense_count);

    if (summary.has_highest_expense) {
        char high_str[CURRENCY_BUF_LEN];
        char date_str[16];
        format_currency(summary.highest_expense.amount, high_str, sizeof(high_str));
        format_date(summary.highest_expense.date, date_str, sizeof(date_str));
        printf("Highest Expense        : %s - %s (%s on %s)\n",
               high_str,
               summary.highest_expense.title,
               category_to_string(summary.highest_expense.category),
               date_str);
    } else {
        printf("Highest Expense        : None\n");
    }

    /* Show budget status if a budget is configured for this month */
    if (budget != NULL && budget->is_set &&
        budget->month == month && budget->year == year) {
        double spent = 0.0;
        double remaining = 0.0;
        double ratio = 0.0;
        BudgetAlertLevel level = evaluate_budget_status(
            list, budget, month, year, &spent, &remaining, &ratio);
        char bud_str[CURRENCY_BUF_LEN];
        char rem_str[CURRENCY_BUF_LEN];

        format_currency(budget->amount, bud_str, sizeof(bud_str));
        format_currency(remaining, rem_str, sizeof(rem_str));

        printf("Monthly Budget         : %s (%.1f%% used)\n", bud_str, ratio * 100.0);
        printf("Budget Remaining       : %s\n", rem_str);
        if (level == BUDGET_WARNING || level == BUDGET_EXCEEDED) {
            putchar('\n');
            print_budget_alert_message(level, budget->amount, spent, remaining);
        }
    }

    if (summary.expense_count > 0) {
        printf("\nCategory-wise Spending:\n");
        print_category_breakdown(summary.category_totals, summary.total_expense);
    } else {
        printf("\nNo expenses recorded in %s %d.\n", month_name(month), year);
    }
}

void display_category_spending(const TransactionList *list) {
    int choice = 0;
    double totals[CAT_COUNT];
    double grand_total = 0.0;
    size_t i;
    int month = 0;
    int year = 0;
    int filter_by_month = 0;
    char total_str[CURRENCY_BUF_LEN];

    clear_screen_separator();
    print_banner("CATEGORY-WISE SPENDING");

    if (list == NULL || list->count == 0) {
        printf("\nNo expense records available yet.\n");
        return;
    }

    printf("\n1. All-Time Spending\n");
    printf("2. Specific Month\n");
    printf("0. Back to Main Menu\n\n");

    if (!read_int_in_range("Enter option: ", 0, 2, &choice) || choice == 0) {
        return;
    }

    if (choice == 2) {
        if (!read_month_year_input("Enter month (YYYY-MM, Enter for current month): ",
                                   1, &month, &year)) {
            return;
        }
        filter_by_month = 1;
    }

    memset(totals, 0, sizeof(totals));
    for (i = 0; i < list->count; i++) {
        const Transaction *txn = &list->items[i];
        int cat_idx;

        if (txn->type != TXN_EXPENSE) {
            continue;
        }
        if (filter_by_month && (txn->date.month != month || txn->date.year != year)) {
            continue;
        }

        cat_idx = (int)txn->category - 1;
        if (cat_idx < 0 || cat_idx >= CAT_COUNT) {
            cat_idx = CAT_OTHER - 1;
        }
        totals[cat_idx] += txn->amount;
        grand_total += txn->amount;
    }

    if (grand_total <= 0.0) {
        if (filter_by_month) {
            printf("\nNo expenses recorded for %s %d.\n", month_name(month), year);
        } else {
            printf("\nNo expenses recorded yet.\n");
        }
        return;
    }

    putchar('\n');
    if (filter_by_month) {
        printf("Spending Breakdown for %s %d:\n", month_name(month), year);
    } else {
        printf("All-Time Spending Breakdown:\n");
    }

    print_category_breakdown(totals, grand_total);
    format_currency(grand_total, total_str, sizeof(total_str));
    printf("Total Expenses: %s\n", total_str);
}
