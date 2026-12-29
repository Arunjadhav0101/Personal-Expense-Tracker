#include "tracker.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
    #include <direct.h>
    #include <windows.h>
#else
    #include <sys/stat.h>
    #include <sys/types.h>
#endif

/* Pure-ASCII UTF-8 encoding of the Indian Rupee sign (U+20B9) */
#define RUPEE_UTF8  "\xE2\x82\xB9"
#define RUPEE_ASCII "Rs."

static int g_use_utf8_currency = 1;

/* =========================================================================
 * Platform Initialization & Console Formatting
 * ========================================================================= */

void init_console_encoding(void) {
    const char *ascii_env = getenv("TRACKER_ASCII");
    if (ascii_env != NULL && ascii_env[0] == '1') {
        g_use_utf8_currency = 0;
        return;
    }

#ifdef _WIN32
    if (SetConsoleOutputCP(CP_UTF8) && SetConsoleCP(CP_UTF8)) {
        g_use_utf8_currency = 1;
    } else {
        g_use_utf8_currency = 0;
    }
#else
    const char *lang = getenv("LC_ALL");
    if (lang == NULL || lang[0] == '\0') {
        lang = getenv("LC_CTYPE");
    }
    if (lang == NULL || lang[0] == '\0') {
        lang = getenv("LANG");
    }

    if (lang != NULL && (strcmp(lang, "C") == 0 || strcmp(lang, "POSIX") == 0)) {
        g_use_utf8_currency = 0;
    } else {
        g_use_utf8_currency = 1;
    }
#endif
}

const char *get_currency_symbol(void) {
    return g_use_utf8_currency ? RUPEE_UTF8 : RUPEE_ASCII;
}

int ensure_data_directory(void) {
#ifdef _WIN32
    if (_mkdir(DATA_DIR) == 0 || errno == EEXIST) {
        return 1;
    }
#else
    if (mkdir(DATA_DIR, 0755) == 0 || errno == EEXIST) {
        return 1;
    }
#endif
    fprintf(stderr, "Error: Could not create directory '%s': %s\n",
            DATA_DIR, strerror(errno));
    return 0;
}

void print_divider(char ch, int width) {
    int i;
    for (i = 0; i < width; i++) {
        putchar(ch);
    }
    putchar('\n');
}

void clear_screen_separator(void) {
    putchar('\n');
}

void print_banner(const char *title) {
    size_t len = strlen(title);
    int width = 40;
    int padding = 0;
    int i;

    if ((int)len + 4 > width) {
        width = (int)len + 4;
    }
    padding = (width - (int)len) / 2;

    print_divider('=', width);
    for (i = 0; i < padding; i++) {
        putchar(' ');
    }
    printf("%s\n", title);
    print_divider('=', width);
}

void pause_for_enter(void) {
    char dummy[8];
    printf("\nPress Enter to continue...");
    fflush(stdout);
    if (fgets(dummy, (int)sizeof(dummy), stdin) != NULL) {
        size_t len = strlen(dummy);
        if (len > 0 && dummy[len - 1] != '\n') {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {
                /* Discard remaining characters on line */
            }
        }
    }
}

/* =========================================================================
 * Safe Input & String Helpers
 * ========================================================================= */

void trim_whitespace(char *str) {
    size_t start = 0;
    size_t len;
    size_t end;

    if (str == NULL) {
        return;
    }

    len = strlen(str);
    while (start < len && isspace((unsigned char)str[start])) {
        start++;
    }

    end = len;
    while (end > start && isspace((unsigned char)str[end - 1])) {
        end--;
    }

    if (start > 0) {
        memmove(str, str + start, end - start);
    }
    str[end - start] = '\0';
}

void to_uppercase_str(const char *src, char *dst, size_t dst_size) {
    size_t i = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    while (src[i] != '\0' && i + 1 < dst_size) {
        dst[i] = (char)toupper((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

int str_equals_ignore_case(const char *a, const char *b) {
    size_t i = 0;

    if (a == NULL || b == NULL) {
        return 0;
    }

    while (a[i] != '\0' && b[i] != '\0') {
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

int read_line(const char *prompt, char *buffer, size_t size) {
    size_t len;

    if (buffer == NULL || size == 0) {
        return -1;
    }

    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }

    if (fgets(buffer, (int)size, stdin) == NULL) {
        return -1; /* EOF or read error */
    }

    len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
        if (len > 1 && buffer[len - 2] == '\r') {
            buffer[len - 2] = '\0';
        }
        return 1;
    }

    if (!feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
            /* Flush overflow characters */
        }
        return 0; /* Input was truncated */
    }

    return 1;
}

int read_int_in_range(const char *prompt, int min_val, int max_val, int *out_val) {
    char buf[INPUT_BUF_LEN];

    while (1) {
        char *endptr = NULL;
        long val;
        int status = read_line(prompt, buf, sizeof(buf));

        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Input is too long. Please try again.\n");
            continue;
        }

        trim_whitespace(buf);
        if (buf[0] == '\0') {
            printf("Error: Please enter a number between %d and %d.\n", min_val, max_val);
            continue;
        }

        errno = 0;
        val = strtol(buf, &endptr, 10);
        if (errno == ERANGE || endptr == buf || *endptr != '\0' ||
            val < min_val || val > max_val) {
            printf("Error: Invalid selection. Enter a whole number between %d and %d.\n",
                   min_val, max_val);
            continue;
        }

        *out_val = (int)val;
        return 1;
    }
}

int read_positive_amount(const char *prompt, double *out_amount) {
    char buf[INPUT_BUF_LEN];

    while (1) {
        char *endptr = NULL;
        double val;
        int status = read_line(prompt, buf, sizeof(buf));

        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Input is too long. Please try again.\n");
            continue;
        }

        trim_whitespace(buf);
        if (buf[0] == '\0') {
            printf("Error: Amount cannot be empty.\n");
            continue;
        }

        errno = 0;
        val = strtod(buf, &endptr);
        if (errno == ERANGE || endptr == buf || *endptr != '\0' || !isfinite(val)) {
            printf("Error: Please enter a valid numeric amount (e.g., 500 or 1250.50).\n");
            continue;
        }

        if (val <= 0.0) {
            printf("Error: Amount must be greater than zero. Negative or zero values are not allowed.\n");
            continue;
        }

        if (val > 999999999.99) {
            printf("Error: Amount is too large. Please enter a value under 100 crore.\n");
            continue;
        }

        /* Round to nearest paise (2 decimal places) */
        *out_amount = floor(val * 100.0 + 0.5) / 100.0;
        return 1;
    }
}

int read_non_empty_string(const char *prompt, char *buffer, size_t size) {
    char temp[INPUT_BUF_LEN];

    while (1) {
        int status = read_line(prompt, temp, sizeof(temp));
        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Input is too long. Maximum %lu characters allowed.\n",
                   (unsigned long)(size - 1));
            continue;
        }

        trim_whitespace(temp);
        if (temp[0] == '\0') {
            printf("Error: This field cannot be empty.\n");
            continue;
        }

        if (strlen(temp) >= size) {
            printf("Error: Input exceeds maximum length of %lu characters.\n",
                   (unsigned long)(size - 1));
            continue;
        }

        strncpy(buffer, temp, size - 1);
        buffer[size - 1] = '\0';
        return 1;
    }
}

int read_optional_string(const char *prompt, char *buffer, size_t size) {
    char temp[INPUT_BUF_LEN];

    while (1) {
        int status = read_line(prompt, temp, sizeof(temp));
        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Input is too long. Maximum %lu characters allowed.\n",
                   (unsigned long)(size - 1));
            continue;
        }

        trim_whitespace(temp);
        if (strlen(temp) >= size) {
            printf("Error: Input exceeds maximum length of %lu characters.\n",
                   (unsigned long)(size - 1));
            continue;
        }

        strncpy(buffer, temp, size - 1);
        buffer[size - 1] = '\0';
        return 1;
    }
}

int read_date_input(const char *prompt, int allow_default_today, Date *out_date) {
    char buf[INPUT_BUF_LEN];
    Date today = get_current_date();

    while (1) {
        int status = read_line(prompt, buf, sizeof(buf));
        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Date input is too long. Use YYYY-MM-DD format.\n");
            continue;
        }

        trim_whitespace(buf);
        if (buf[0] == '\0' && allow_default_today) {
            *out_date = today;
            return 1;
        }

        if (parse_date_string(buf, out_date)) {
            return 1;
        }

        printf("Error: Invalid date. Please enter a valid calendar date in YYYY-MM-DD format (e.g., %04d-%02d-%02d).\n",
               today.year, today.month, today.day);
    }
}

int read_month_year_input(const char *prompt, int allow_default_current, int *out_month, int *out_year) {
    char buf[INPUT_BUF_LEN];
    Date today = get_current_date();

    while (1) {
        int y = 0;
        int m = 0;
        char extra = '\0';
        int status = read_line(prompt, buf, sizeof(buf));

        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Input is too long. Use YYYY-MM format.\n");
            continue;
        }

        trim_whitespace(buf);
        if (buf[0] == '\0' && allow_default_current) {
            *out_month = today.month;
            *out_year = today.year;
            return 1;
        }

        if (sscanf(buf, "%d-%d%c", &y, &m, &extra) == 2 &&
            y >= MIN_YEAR && y <= MAX_YEAR && m >= 1 && m <= 12) {
            *out_month = m;
            *out_year = y;
            return 1;
        }

        if (sscanf(buf, "%d/%d%c", &m, &y, &extra) == 2 &&
            y >= MIN_YEAR && y <= MAX_YEAR && m >= 1 && m <= 12) {
            *out_month = m;
            *out_year = y;
            return 1;
        }

        printf("Error: Invalid month/year. Please use YYYY-MM (e.g., %04d-%02d).\n",
               today.year, today.month);
    }
}

int read_confirmation(const char *prompt) {
    char buf[INPUT_BUF_LEN];

    while (1) {
        int status = read_line(prompt, buf, sizeof(buf));
        if (status == -1) {
            return 0;
        }
        if (status == 0) {
            printf("Error: Please enter y or n.\n");
            continue;
        }

        trim_whitespace(buf);
        if (str_equals_ignore_case(buf, "y") || str_equals_ignore_case(buf, "yes")) {
            return 1;
        }
        if (str_equals_ignore_case(buf, "n") || str_equals_ignore_case(buf, "no")) {
            return 0;
        }

        printf("Error: Please enter 'y' for yes or 'n' for no.\n");
    }
}

/* =========================================================================
 * Date Handling & Validation
 * ========================================================================= */

Date get_current_date(void) {
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    Date today = {2026, 1, 1};

    if (local != NULL) {
        today.year = local->tm_year + 1900;
        today.month = local->tm_mon + 1;
        today.day = local->tm_mday;
    }
    return today;
}

int is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int days_in_month(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return days[month - 1];
}

int is_valid_date(Date date) {
    if (date.year < MIN_YEAR || date.year > MAX_YEAR) {
        return 0;
    }
    if (date.month < 1 || date.month > 12) {
        return 0;
    }
    if (date.day < 1 || date.day > days_in_month(date.year, date.month)) {
        return 0;
    }
    return 1;
}

int parse_date_string(const char *str, Date *out_date) {
    Date d = {0, 0, 0};
    int i;

    if (str == NULL || out_date == NULL) {
        return 0;
    }

    /* Strictly require YYYY-MM-DD (10 characters) */
    if (strlen(str) != 10 || str[4] != '-' || str[7] != '-') {
        return 0;
    }

    for (i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            continue;
        }
        if (!isdigit((unsigned char)str[i])) {
            return 0;
        }
    }

    d.year = (str[0] - '0') * 1000 + (str[1] - '0') * 100 +
             (str[2] - '0') * 10 + (str[3] - '0');
    d.month = (str[5] - '0') * 10 + (str[6] - '0');
    d.day = (str[8] - '0') * 10 + (str[9] - '0');

    if (!is_valid_date(d)) {
        return 0;
    }

    *out_date = d;
    return 1;
}

int compare_dates(Date a, Date b) {
    if (a.year != b.year) {
        return (a.year < b.year) ? -1 : 1;
    }
    if (a.month != b.month) {
        return (a.month < b.month) ? -1 : 1;
    }
    if (a.day != b.day) {
        return (a.day < b.day) ? -1 : 1;
    }
    return 0;
}

void format_date(Date date, char *buffer, size_t size) {
    snprintf(buffer, size, "%04d-%02d-%02d", date.year, date.month, date.day);
}

const char *month_name(int month) {
    static const char *names[12] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    if (month < 1 || month > 12) {
        return "Invalid";
    }
    return names[month - 1];
}

/* =========================================================================
 * Currency Formatting (Indian Numbering System)
 * ========================================================================= */

void format_currency(double amount, char *buffer, size_t size) {
    char raw[64];
    char grouped[64];
    char *dot;
    size_t int_len;
    size_t i;
    size_t g = 0;
    int is_negative = 0;
    double abs_amount = amount;
    const char *symbol = get_currency_symbol();

    if (buffer == NULL || size == 0) {
        return;
    }

    if (amount < 0.0) {
        is_negative = 1;
        abs_amount = -amount;
    }

    snprintf(raw, sizeof(raw), "%.2f", abs_amount);
    if (strcmp(raw, "0.00") == 0) {
        is_negative = 0;
    }

    dot = strchr(raw, '.');
    int_len = (dot != NULL) ? (size_t)(dot - raw) : strlen(raw);

    /* Apply Indian digit grouping: last 3 digits, then pairs of 2 digits */
    for (i = 0; i < int_len && g + 2 < sizeof(grouped); i++) {
        size_t remaining;
        grouped[g++] = raw[i];
        remaining = int_len - 1 - i;
        if (remaining >= 3 && (remaining == 3 || ((remaining - 3) % 2 == 0))) {
            grouped[g++] = ',';
        }
    }
    grouped[g] = '\0';

    if (dot != NULL && strcmp(dot, ".00") != 0) {
        snprintf(buffer, size, "%s%s%s%s",
                 is_negative ? "-" : "", symbol, grouped, dot);
    } else {
        snprintf(buffer, size, "%s%s%s",
                 is_negative ? "-" : "", symbol, grouped);
    }
}

void print_utf8_padded(const char *str, int target_width) {
    int visual_len = 0;
    const unsigned char *p = (const unsigned char *)str;
    int pad;

    if (str == NULL) {
        for (pad = 0; pad < target_width; pad++) {
            putchar(' ');
        }
        return;
    }

    while (*p != '\0') {
        /* Count UTF-8 code points (skip continuation bytes 10xxxxxx) */
        if ((*p & 0xC0) != 0x80) {
            visual_len++;
        }
        p++;
    }

    printf("%s", str);
    for (pad = visual_len; pad < target_width; pad++) {
        putchar(' ');
    }
}

/* =========================================================================
 * Financial Dashboard & Main Menu
 * ========================================================================= */

void display_dashboard(const TransactionList *list, const Budget *budget) {
    double total_income = calculate_total_income(list);
    double total_expenses = calculate_total_expenses(list);
    double current_balance = total_income - total_expenses;

    char inc_str[CURRENCY_BUF_LEN];
    char exp_str[CURRENCY_BUF_LEN];
    char bal_str[CURRENCY_BUF_LEN];
    char bud_str[CURRENCY_BUF_LEN];
    char rem_str[CURRENCY_BUF_LEN];

    format_currency(total_income, inc_str, sizeof(inc_str));
    format_currency(total_expenses, exp_str, sizeof(exp_str));
    format_currency(current_balance, bal_str, sizeof(bal_str));

    clear_screen_separator();
    print_banner(APP_NAME);
    putchar('\n');
    printf("Total Income       : %s\n", inc_str);
    printf("Total Expenses     : %s\n", exp_str);
    printf("Current Balance    : %s\n", bal_str);

    if (budget != NULL && budget->is_set) {
        double spent = 0.0;
        double remaining = 0.0;
        double ratio = 0.0;
        BudgetAlertLevel level = evaluate_budget_status(
            list, budget, budget->month, budget->year,
            &spent, &remaining, &ratio);

        format_currency(budget->amount, bud_str, sizeof(bud_str));
        format_currency(remaining, rem_str, sizeof(rem_str));

        printf("Monthly Budget     : %s (%s %d)\n",
               bud_str, month_name(budget->month), budget->year);
        printf("Budget Remaining   : %s\n", rem_str);
        if (level == BUDGET_WARNING || level == BUDGET_EXCEEDED) {
            putchar('\n');
            print_budget_alert_message(level, budget->amount, spent, remaining);
        }
    } else {
        printf("Monthly Budget     : Not Set\n");
        printf("Budget Remaining   : N/A (Use option 11 to set budget)\n");
    }

    putchar('\n');
    print_divider('=', 40);
    printf("Total Records      : %lu\n", (unsigned long)list->count);
}

void display_main_menu(void) {
    clear_screen_separator();
    print_banner(APP_NAME);
    putchar('\n');
    printf("1. Dashboard\n");
    printf("2. Add Income\n");
    printf("3. Add Expense\n");
    printf("4. View All Transactions\n");
    printf("5. View Income Records\n");
    printf("6. View Expense Records\n");
    printf("7. Search Transaction\n");
    printf("8. Delete Transaction\n");
    printf("9. Monthly Report\n");
    printf("10. Category-wise Spending\n");
    printf("11. Set Monthly Budget\n");
    printf("12. Check Budget Status\n");
    printf("0. Exit\n");
    putchar('\n');
    print_divider('=', 40);
}

/* =========================================================================
 * Application Entry Point
 * ========================================================================= */

int main(void) {
    TransactionList transactions;
    Budget budget;
    int running = 1;

    init_console_encoding();

    if (!ensure_data_directory()) {
        fprintf(stderr, "Warning: Data persistence may not work until the '%s' folder is writable.\n",
                DATA_DIR);
    }

    if (!init_transaction_list(&transactions)) {
        fprintf(stderr, "Fatal Error: Unable to allocate memory for transactions.\n");
        return EXIT_FAILURE;
    }

    init_default_budget(&budget);

    if (!load_transactions(&transactions, TRANSACTIONS_FILE)) {
        fprintf(stderr, "Warning: Could not load existing transactions. Starting with an empty list.\n");
    }

    if (!load_budget(&budget, BUDGET_FILE)) {
        fprintf(stderr, "Warning: Could not load budget data. Starting with no budget configured.\n");
    }

    while (running) {
        int choice = -1;

        display_main_menu();
        if (!read_int_in_range("Enter your choice: ", 0, 12, &choice)) {
            printf("\nInput stream ended. Exiting %s.\n", APP_NAME);
            break;
        }

        switch (choice) {
            case 1:
                display_dashboard(&transactions, &budget);
                break;
            case 2:
                add_income(&transactions);
                break;
            case 3:
                add_expense(&transactions, &budget);
                break;
            case 4:
                view_all_transactions(&transactions);
                break;
            case 5:
                view_income_records(&transactions);
                break;
            case 6:
                view_expense_records(&transactions);
                break;
            case 7:
                search_transactions_menu(&transactions);
                break;
            case 8:
                delete_transaction_menu(&transactions);
                break;
            case 9:
                display_monthly_report(&transactions, &budget);
                break;
            case 10:
                display_category_spending(&transactions);
                break;
            case 11:
                set_monthly_budget(&budget);
                break;
            case 12:
                check_budget_status(&transactions, &budget);
                break;
            case 0:
                running = 0;
                printf("\nThank you for using %s. Goodbye!\n", APP_NAME);
                break;
            default:
                printf("Error: Invalid choice. Please select a number between 0 and 12.\n");
                break;
        }

        if (running) {
            pause_for_enter();
        }
    }

    free_transaction_list(&transactions);
    return EXIT_SUCCESS;
}
