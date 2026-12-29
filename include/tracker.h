#ifndef TRACKER_H
#define TRACKER_H

#include <stddef.h>
#include <stdint.h>

/* =========================================================================
 * Constants and Configuration
 * ========================================================================= */

#define APP_NAME            "PERSONAL EXPENSE TRACKER"
#define DATA_DIR            "data"
#define TRANSACTIONS_FILE   "data/transactions.dat"
#define BUDGET_FILE         "data/budget.dat"

#define TITLE_LEN           64
#define DESC_LEN            128
#define INPUT_BUF_LEN       256
#define CURRENCY_BUF_LEN    64

#define INITIAL_CAPACITY    16
#define MIN_YEAR            1900
#define MAX_YEAR            2100

#define BUDGET_WARN_RATIO   0.80
#define BUDGET_EXCEED_RATIO 1.00

#define TXN_FILE_MAGIC      "PETX"
#define BUDGET_FILE_MAGIC   "PETB"
#define FILE_FORMAT_VERSION 1U

/* =========================================================================
 * Enumerations
 * ========================================================================= */

typedef enum {
    TXN_INCOME  = 1,
    TXN_EXPENSE = 2
} TransactionType;

typedef enum {
    CAT_FOOD = 1,
    CAT_TRANSPORTATION,
    CAT_SHOPPING,
    CAT_EDUCATION,
    CAT_HEALTHCARE,
    CAT_ENTERTAINMENT,
    CAT_BILLS,
    CAT_OTHER,
    CAT_COUNT = CAT_OTHER
} ExpenseCategory;

typedef enum {
    BUDGET_NOT_SET = 0,
    BUDGET_OK,
    BUDGET_WARNING,
    BUDGET_EXCEEDED
} BudgetAlertLevel;

/* =========================================================================
 * Data Structures
 * ========================================================================= */

typedef struct {
    int year;
    int month;
    int day;
} Date;

typedef struct {
    int id;
    TransactionType type;
    ExpenseCategory category;
    char title[TITLE_LEN];       /* Income source or expense title */
    char description[DESC_LEN];  /* Optional notes */
    double amount;
    Date date;
} Transaction;

typedef struct {
    Transaction *items;
    size_t count;
    size_t capacity;
    int next_id;
} TransactionList;

typedef struct {
    int is_set;
    double amount;
    int month;
    int year;
    Date updated_on;
} Budget;

typedef struct {
    char magic[4];
    uint32_t version;
    int next_id;
    uint32_t count;
} TransactionFileHeader;

typedef struct {
    char magic[4];
    uint32_t version;
    Budget budget;
} BudgetFileRecord;

typedef struct {
    int year;
    int month;
    double total_income;
    double total_expense;
    double savings;
    int income_count;
    int expense_count;
    int has_highest_expense;
    Transaction highest_expense;
    double category_totals[CAT_COUNT];
} MonthlySummary;

/* =========================================================================
 * Utility, Input Validation, and UI Functions (main.c)
 * ========================================================================= */

void init_console_encoding(void);
int ensure_data_directory(void);
void clear_screen_separator(void);
void print_banner(const char *title);
void print_divider(char ch, int width);
void pause_for_enter(void);

int read_line(const char *prompt, char *buffer, size_t size);
void trim_whitespace(char *str);
void to_uppercase_str(const char *src, char *dst, size_t dst_size);
int str_equals_ignore_case(const char *a, const char *b);
int read_int_in_range(const char *prompt, int min_val, int max_val, int *out_val);
int read_positive_amount(const char *prompt, double *out_amount);
int read_non_empty_string(const char *prompt, char *buffer, size_t size);
int read_optional_string(const char *prompt, char *buffer, size_t size);
int read_date_input(const char *prompt, int allow_default_today, Date *out_date);
int read_month_year_input(const char *prompt, int allow_default_current, int *out_month, int *out_year);
int read_confirmation(const char *prompt);

Date get_current_date(void);
int is_leap_year(int year);
int days_in_month(int year, int month);
int is_valid_date(Date date);
int parse_date_string(const char *str, Date *out_date);
int compare_dates(Date a, Date b);
void format_date(Date date, char *buffer, size_t size);
const char *month_name(int month);

void format_currency(double amount, char *buffer, size_t size);
const char *get_currency_symbol(void);
void print_utf8_padded(const char *str, int target_width);

void display_dashboard(const TransactionList *list, const Budget *budget);
void display_main_menu(void);

/* =========================================================================
 * Transaction Management and File Persistence (transaction.c)
 * ========================================================================= */

int init_transaction_list(TransactionList *list);
void free_transaction_list(TransactionList *list);
int add_transaction_record(TransactionList *list, Transaction *txn);
int has_duplicate_id(const TransactionList *list, int id);
int find_transaction_index_by_id(const TransactionList *list, int id);
const Transaction *find_transaction_by_id(const TransactionList *list, int id);
int remove_transaction_by_index(TransactionList *list, size_t index);

int load_transactions(TransactionList *list, const char *filepath);
int save_transactions(const TransactionList *list, const char *filepath);

const char *category_to_string(ExpenseCategory category);
const char *category_to_upper(ExpenseCategory category);
const char *transaction_type_code(TransactionType type);
void display_category_menu(void);
int prompt_expense_category(ExpenseCategory *out_category);

void print_transaction_table_header(void);
void print_transaction_row(const Transaction *txn);
void print_transaction_details(const Transaction *txn);

void view_all_transactions(const TransactionList *list);
void search_transactions_menu(const TransactionList *list);
void delete_transaction_menu(TransactionList *list);

/* =========================================================================
 * Income Management (income.c)
 * ========================================================================= */

void add_income(TransactionList *list);
void view_income_records(const TransactionList *list);
double calculate_total_income(const TransactionList *list);
double calculate_monthly_income(const TransactionList *list, int month, int year);

/* =========================================================================
 * Expense Management (expense.c)
 * ========================================================================= */

void add_expense(TransactionList *list, const Budget *budget);
void view_expense_records(const TransactionList *list);
void delete_expense(TransactionList *list);
void search_expenses_by_date(const TransactionList *list);
void search_expenses_by_category(const TransactionList *list);
double calculate_total_expenses(const TransactionList *list);
double calculate_monthly_expenses(const TransactionList *list, int month, int year);

/* =========================================================================
 * Reports and Analytics (reports.c)
 * ========================================================================= */

void calculate_monthly_summary(const TransactionList *list, int month, int year, MonthlySummary *summary);
void display_monthly_report(const TransactionList *list, const Budget *budget);
void display_category_spending(const TransactionList *list);
void print_category_breakdown(const double category_totals[CAT_COUNT], double total_expense);
void print_progress_bar(double ratio, int width);

/* =========================================================================
 * Budget Management (budget.c)
 * ========================================================================= */

void init_default_budget(Budget *budget);
int load_budget(Budget *budget, const char *filepath);
int save_budget(const Budget *budget, const char *filepath);
void set_monthly_budget(Budget *budget);
void check_budget_status(const TransactionList *list, const Budget *budget);
BudgetAlertLevel evaluate_budget_status(const TransactionList *list,
                                        const Budget *budget,
                                        int month,
                                        int year,
                                        double *out_spent,
                                        double *out_remaining,
                                        double *out_usage_ratio);
void print_budget_alert_message(BudgetAlertLevel level, double budget_amount, double spent, double remaining);

#endif /* TRACKER_H */
