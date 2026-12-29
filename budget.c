#include "tracker.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Budget Management & Persistence Module
 * ========================================================================= */

void init_default_budget(Budget *budget) {
    if (budget == NULL) {
        return;
    }
    memset(budget, 0, sizeof(*budget));
    budget->is_set = 0;
}

int load_budget(Budget *budget, const char *filepath) {
    FILE *fp;
    BudgetFileRecord record;
    long file_size;

    if (budget == NULL || filepath == NULL) {
        return 0;
    }

    fp = fopen(filepath, "rb");
    if (fp == NULL) {
        if (errno == ENOENT) {
            /* Missing file on first run is normal */
            return 1;
        }
        fprintf(stderr, "Error: Could not open '%s' for reading: %s\n",
                filepath, strerror(errno));
        return 0;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "Error: Could not seek in '%s': %s\n", filepath, strerror(errno));
        fclose(fp);
        return 0;
    }

    file_size = ftell(fp);
    if (file_size < 0) {
        fprintf(stderr, "Error: Could not determine size of '%s': %s\n", filepath, strerror(errno));
        fclose(fp);
        return 0;
    }

    /* Handle empty 0-byte budget file gracefully */
    if (file_size == 0) {
        fclose(fp);
        return 1;
    }

    rewind(fp);
    if (fread(&record, sizeof(record), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to read budget record from '%s'.\n", filepath);
        fclose(fp);
        return 0;
    }

    if (fclose(fp) != 0) {
        fprintf(stderr, "Error: Failed to close '%s': %s\n", filepath, strerror(errno));
        return 0;
    }

    if (memcmp(record.magic, BUDGET_FILE_MAGIC, 4) != 0 ||
        record.version != FILE_FORMAT_VERSION) {
        fprintf(stderr, "Error: Unrecognized or corrupted format in '%s'.\n", filepath);
        return 0;
    }

    if (record.budget.is_set &&
        (record.budget.amount <= 0.0 ||
         record.budget.month < 1 || record.budget.month > 12 ||
         record.budget.year < MIN_YEAR || record.budget.year > MAX_YEAR)) {
        fprintf(stderr, "Warning: Ignoring invalid budget values in '%s'.\n", filepath);
        init_default_budget(budget);
        return 1;
    }

    *budget = record.budget;
    return 1;
}

int save_budget(const Budget *budget, const char *filepath) {
    FILE *fp;
    BudgetFileRecord record;
    char temp_path[256];

    if (budget == NULL || filepath == NULL) {
        return 0;
    }

    ensure_data_directory();

    snprintf(temp_path, sizeof(temp_path), "%s.tmp", filepath);
    fp = fopen(temp_path, "wb");
    if (fp == NULL) {
        fprintf(stderr, "Error: Could not open '%s' for writing: %s\n",
                temp_path, strerror(errno));
        return 0;
    }

    memset(&record, 0, sizeof(record));
    memcpy(record.magic, BUDGET_FILE_MAGIC, 4);
    record.version = FILE_FORMAT_VERSION;
    record.budget = *budget;

    if (fwrite(&record, sizeof(record), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to write budget record to '%s': %s\n",
                temp_path, strerror(errno));
        fclose(fp);
        remove(temp_path);
        return 0;
    }

    if (fclose(fp) != 0) {
        fprintf(stderr, "Error: Failed to flush '%s': %s\n",
                temp_path, strerror(errno));
        remove(temp_path);
        return 0;
    }

    remove(filepath);
    if (rename(temp_path, filepath) != 0) {
        fprintf(stderr, "Error: Failed to finalize '%s': %s\n",
                filepath, strerror(errno));
        return 0;
    }

    return 1;
}

void set_monthly_budget(Budget *budget) {
    Budget updated;
    Budget previous;
    char amt_str[CURRENCY_BUF_LEN];

    if (budget == NULL) {
        return;
    }

    clear_screen_separator();
    print_banner("SET MONTHLY BUDGET");
    putchar('\n');

    if (budget->is_set) {
        format_currency(budget->amount, amt_str, sizeof(amt_str));
        printf("Current Budget: %s for %s %d\n\n",
               amt_str, month_name(budget->month), budget->year);
    }

    previous = *budget;
    memset(&updated, 0, sizeof(updated));

    if (!read_positive_amount("Enter Monthly Budget Amount: ", &updated.amount)) {
        return;
    }

    if (!read_month_year_input("Target Month (YYYY-MM, Enter for current month): ",
                               1, &updated.month, &updated.year)) {
        return;
    }

    updated.is_set = 1;
    updated.updated_on = get_current_date();

    *budget = updated;
    if (!save_budget(budget, BUDGET_FILE)) {
        *budget = previous;
        printf("\nError: Could not save budget to file. Changes reverted.\n");
        return;
    }

    format_currency(budget->amount, amt_str, sizeof(amt_str));
    printf("\nSuccess: Monthly budget set to %s for %s %d.\n",
           amt_str, month_name(budget->month), budget->year);
}

BudgetAlertLevel evaluate_budget_status(const TransactionList *list,
                                        const Budget *budget,
                                        int month,
                                        int year,
                                        double *out_spent,
                                        double *out_remaining,
                                        double *out_usage_ratio) {
    double spent;
    double remaining;
    double ratio;

    if (budget == NULL || !budget->is_set || budget->amount <= 0.0) {
        if (out_spent != NULL) {
            *out_spent = 0.0;
        }
        if (out_remaining != NULL) {
            *out_remaining = 0.0;
        }
        if (out_usage_ratio != NULL) {
            *out_usage_ratio = 0.0;
        }
        return BUDGET_NOT_SET;
    }

    spent = calculate_monthly_expenses(list, month, year);
    remaining = budget->amount - spent;
    ratio = spent / budget->amount;

    if (out_spent != NULL) {
        *out_spent = spent;
    }
    if (out_remaining != NULL) {
        *out_remaining = remaining;
    }
    if (out_usage_ratio != NULL) {
        *out_usage_ratio = ratio;
    }

    if (ratio > BUDGET_EXCEED_RATIO) {
        return BUDGET_EXCEEDED;
    }
    if (ratio >= BUDGET_WARN_RATIO) {
        return BUDGET_WARNING;
    }
    return BUDGET_OK;
}

void print_budget_alert_message(BudgetAlertLevel level,
                                double budget_amount,
                                double spent,
                                double remaining) {
    char diff_str[CURRENCY_BUF_LEN];
    double pct = (budget_amount > 0.0) ? (spent / budget_amount) * 100.0 : 0.0;

    if (level == BUDGET_EXCEEDED) {
        format_currency(-remaining, diff_str, sizeof(diff_str));
        printf("[ALERT] Monthly budget EXCEEDED! (%.1f%% used - over budget by %s)\n",
               pct, diff_str);
    } else if (level == BUDGET_WARNING) {
        format_currency(remaining, diff_str, sizeof(diff_str));
        printf("[WARNING] You have used %.1f%% of your monthly budget! (%s remaining)\n",
               pct, diff_str);
    } else if (level == BUDGET_OK) {
        printf("[OK] Spending is within your monthly budget (%.1f%% used).\n", pct);
    }
}

void check_budget_status(const TransactionList *list, const Budget *budget) {
    double spent = 0.0;
    double remaining = 0.0;
    double ratio = 0.0;
    BudgetAlertLevel level;
    char bud_str[CURRENCY_BUF_LEN];
    char spent_str[CURRENCY_BUF_LEN];
    char rem_str[CURRENCY_BUF_LEN];
    char date_str[16];

    clear_screen_separator();
    print_banner("BUDGET STATUS");
    putchar('\n');

    if (budget == NULL || !budget->is_set) {
        printf("No monthly budget is set yet.\n");
        printf("Use menu option 11 ('Set Monthly Budget') to configure one.\n");
        return;
    }

    level = evaluate_budget_status(list, budget, budget->month, budget->year,
                                   &spent, &remaining, &ratio);

    format_currency(budget->amount, bud_str, sizeof(bud_str));
    format_currency(spent, spent_str, sizeof(spent_str));
    format_currency(remaining, rem_str, sizeof(rem_str));
    format_date(budget->updated_on, date_str, sizeof(date_str));

    printf("Budget Month       : %s %d\n", month_name(budget->month), budget->year);
    printf("Monthly Budget     : %s\n", bud_str);
    printf("Total Expenses     : %s\n", spent_str);
    printf("Budget Remaining   : %s\n", rem_str);
    printf("Budget Used        : %.1f%% ", ratio * 100.0);
    print_progress_bar(ratio, 20);
    putchar('\n');
    printf("Last Updated       : %s\n\n", date_str);

    print_budget_alert_message(level, budget->amount, spent, remaining);
}
