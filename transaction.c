#include "tracker.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Dynamic Transaction List Management
 * ========================================================================= */

int init_transaction_list(TransactionList *list) {
    if (list == NULL) {
        return 0;
    }

    list->items = (Transaction *)malloc(INITIAL_CAPACITY * sizeof(Transaction));
    if (list->items == NULL) {
        list->count = 0;
        list->capacity = 0;
        list->next_id = 1;
        return 0;
    }

    list->count = 0;
    list->capacity = INITIAL_CAPACITY;
    list->next_id = 1;
    return 1;
}

void free_transaction_list(TransactionList *list) {
    if (list == NULL) {
        return;
    }

    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

int has_duplicate_id(const TransactionList *list, int id) {
    size_t i;

    if (list == NULL) {
        return 0;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            return 1;
        }
    }
    return 0;
}

static int ensure_list_capacity(TransactionList *list) {
    size_t new_capacity;
    Transaction *resized;

    if (list->count < list->capacity) {
        return 1;
    }

    new_capacity = (list->capacity == 0) ? INITIAL_CAPACITY : list->capacity * 2;
    resized = (Transaction *)realloc(list->items, new_capacity * sizeof(Transaction));
    if (resized == NULL) {
        fprintf(stderr, "Error: Out of memory while growing transaction list.\n");
        return 0;
    }

    list->items = resized;
    list->capacity = new_capacity;
    return 1;
}

int add_transaction_record(TransactionList *list, Transaction *txn) {
    if (list == NULL || txn == NULL) {
        return 0;
    }

    if (!ensure_list_capacity(list)) {
        return 0;
    }

    /* Guarantee a unique positive transaction ID */
    if (txn->id <= 0 || has_duplicate_id(list, txn->id)) {
        while (has_duplicate_id(list, list->next_id)) {
            list->next_id++;
        }
        txn->id = list->next_id++;
    } else if (txn->id >= list->next_id) {
        list->next_id = txn->id + 1;
    }

    list->items[list->count++] = *txn;
    return 1;
}

int find_transaction_index_by_id(const TransactionList *list, int id) {
    size_t i;

    if (list == NULL) {
        return -1;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            return (int)i;
        }
    }
    return -1;
}

const Transaction *find_transaction_by_id(const TransactionList *list, int id) {
    int idx = find_transaction_index_by_id(list, id);
    if (idx < 0) {
        return NULL;
    }
    return &list->items[idx];
}

int remove_transaction_by_index(TransactionList *list, size_t index) {
    size_t i;

    if (list == NULL || index >= list->count) {
        return 0;
    }

    for (i = index; i + 1 < list->count; i++) {
        list->items[i] = list->items[i + 1];
    }
    list->count--;
    return 1;
}

/* =========================================================================
 * File Persistence (Binary .dat format with header validation)
 * ========================================================================= */

int load_transactions(TransactionList *list, const char *filepath) {
    FILE *fp;
    TransactionFileHeader header;
    long file_size;
    uint32_t i;
    int max_id = 0;

    if (list == NULL || filepath == NULL) {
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

    /* Handle empty 0-byte data file gracefully */
    if (file_size == 0) {
        fclose(fp);
        return 1;
    }

    rewind(fp);
    if (fread(&header, sizeof(header), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to read header from '%s'.\n", filepath);
        fclose(fp);
        return 0;
    }

    if (memcmp(header.magic, TXN_FILE_MAGIC, 4) != 0 ||
        header.version != FILE_FORMAT_VERSION) {
        fprintf(stderr, "Error: Unrecognized or corrupted format in '%s'.\n", filepath);
        fclose(fp);
        return 0;
    }

    if ((size_t)file_size < sizeof(header) ||
        header.count > ((size_t)file_size - sizeof(header)) / sizeof(Transaction)) {
        fprintf(stderr, "Error: File '%s' appears truncated or corrupted.\n", filepath);
        fclose(fp);
        return 0;
    }

    for (i = 0; i < header.count; i++) {
        Transaction txn;
        if (fread(&txn, sizeof(txn), 1, fp) != 1) {
            fprintf(stderr, "Error: Unexpected end of file while reading record %lu from '%s'.\n",
                    (unsigned long)(i + 1), filepath);
            fclose(fp);
            return 0;
        }

        /* Null-terminate fixed strings defensively */
        txn.title[TITLE_LEN - 1] = '\0';
        txn.description[DESC_LEN - 1] = '\0';

        if (!is_valid_date(txn.date) || txn.amount <= 0.0 ||
            (txn.type != TXN_INCOME && txn.type != TXN_EXPENSE)) {
            fprintf(stderr, "Warning: Skipping corrupted transaction record at index %lu.\n",
                    (unsigned long)(i + 1));
            continue;
        }

        if (txn.type == TXN_EXPENSE && (txn.category < CAT_FOOD || txn.category > CAT_COUNT)) {
            txn.category = CAT_OTHER;
        }

        if (txn.id > 0 && has_duplicate_id(list, txn.id)) {
            fprintf(stderr, "Warning: Duplicate transaction ID %d found in file; reassigning.\n",
                    txn.id);
            txn.id = 0; /* add_transaction_record assigns a fresh unique ID */
        }

        if (!add_transaction_record(list, &txn)) {
            fclose(fp);
            return 0;
        }

        if (txn.id > max_id) {
            max_id = txn.id;
        }
    }

    if (header.next_id > list->next_id) {
        list->next_id = header.next_id;
    }
    if (max_id + 1 > list->next_id) {
        list->next_id = max_id + 1;
    }

    if (fclose(fp) != 0) {
        fprintf(stderr, "Error: Failed to close '%s': %s\n", filepath, strerror(errno));
        return 0;
    }

    return 1;
}

int save_transactions(const TransactionList *list, const char *filepath) {
    FILE *fp;
    TransactionFileHeader header;
    char temp_path[256];

    if (list == NULL || filepath == NULL) {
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

    memset(&header, 0, sizeof(header));
    memcpy(header.magic, TXN_FILE_MAGIC, 4);
    header.version = FILE_FORMAT_VERSION;
    header.next_id = list->next_id;
    header.count = (uint32_t)list->count;

    if (fwrite(&header, sizeof(header), 1, fp) != 1) {
        fprintf(stderr, "Error: Failed to write header to '%s': %s\n",
                temp_path, strerror(errno));
        fclose(fp);
        remove(temp_path);
        return 0;
    }

    if (list->count > 0 &&
        fwrite(list->items, sizeof(Transaction), list->count, fp) != list->count) {
        fprintf(stderr, "Error: Failed to write transaction records to '%s': %s\n",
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

    /* Replace original file safely on both Windows and Linux */
    remove(filepath);
    if (rename(temp_path, filepath) != 0) {
        fprintf(stderr, "Error: Failed to finalize '%s': %s\n",
                filepath, strerror(errno));
        return 0;
    }

    return 1;
}

/* =========================================================================
 * Category & Type Helpers
 * ========================================================================= */

const char *category_to_string(ExpenseCategory category) {
    switch (category) {
        case CAT_FOOD:           return "Food";
        case CAT_TRANSPORTATION: return "Transportation";
        case CAT_SHOPPING:       return "Shopping";
        case CAT_EDUCATION:      return "Education";
        case CAT_HEALTHCARE:     return "Healthcare";
        case CAT_ENTERTAINMENT:  return "Entertainment";
        case CAT_BILLS:          return "Bills";
        case CAT_OTHER:          return "Other";
        default:                 return "Other";
    }
}

const char *category_to_upper(ExpenseCategory category) {
    switch (category) {
        case CAT_FOOD:           return "FOOD";
        case CAT_TRANSPORTATION: return "TRANSPORTATION";
        case CAT_SHOPPING:       return "SHOPPING";
        case CAT_EDUCATION:      return "EDUCATION";
        case CAT_HEALTHCARE:     return "HEALTHCARE";
        case CAT_ENTERTAINMENT:  return "ENTERTAINMENT";
        case CAT_BILLS:          return "BILLS";
        case CAT_OTHER:          return "OTHER";
        default:                 return "OTHER";
    }
}

const char *transaction_type_code(TransactionType type) {
    return (type == TXN_INCOME) ? "INC" : "EXP";
}

void display_category_menu(void) {
    int i;
    printf("\nSelect Expense Category:\n");
    for (i = 1; i <= CAT_COUNT; i++) {
        printf("  %d. %s\n", i, category_to_string((ExpenseCategory)i));
    }
}

int prompt_expense_category(ExpenseCategory *out_category) {
    int choice = 0;

    if (out_category == NULL) {
        return 0;
    }

    display_category_menu();
    if (!read_int_in_range("Enter category (1-8): ", 1, CAT_COUNT, &choice)) {
        return 0;
    }

    *out_category = (ExpenseCategory)choice;
    return 1;
}

/* =========================================================================
 * Table Formatting & Display
 * ========================================================================= */

void print_transaction_table_header(void) {
    print_divider('-', 76);
    printf("%-4s | %-4s | %-14s | %-13s | %-10s | %s\n",
           "ID", "TYPE", "CATEGORY", "AMOUNT", "DATE", "TITLE");
    print_divider('-', 76);
}

void print_transaction_row(const Transaction *txn) {
    char cat_col[16];
    char amt_col[CURRENCY_BUF_LEN];
    char date_col[16];

    if (txn == NULL) {
        return;
    }

    if (txn->type == TXN_INCOME) {
        to_uppercase_str(txn->title, cat_col, sizeof(cat_col));
    } else {
        strncpy(cat_col, category_to_upper(txn->category), sizeof(cat_col) - 1);
        cat_col[sizeof(cat_col) - 1] = '\0';
    }

    format_currency(txn->amount, amt_col, sizeof(amt_col));
    format_date(txn->date, date_col, sizeof(date_col));

    printf("%-4d | %-4s | %-14.14s | ",
           txn->id,
           transaction_type_code(txn->type),
           cat_col);
    print_utf8_padded(amt_col, 13);
    printf(" | %-10s | %.18s\n", date_col, txn->title);
}

void print_transaction_details(const Transaction *txn) {
    char amt_col[CURRENCY_BUF_LEN];
    char date_col[16];

    if (txn == NULL) {
        return;
    }

    format_currency(txn->amount, amt_col, sizeof(amt_col));
    format_date(txn->date, date_col, sizeof(date_col));

    print_divider('-', 45);
    printf("Transaction ID : %d\n", txn->id);
    printf("Type           : %s\n", (txn->type == TXN_INCOME) ? "Income" : "Expense");
    if (txn->type == TXN_INCOME) {
        printf("Source         : %s\n", txn->title);
    } else {
        printf("Title          : %s\n", txn->title);
        printf("Category       : %s\n", category_to_string(txn->category));
    }
    printf("Amount         : %s\n", amt_col);
    printf("Date           : %s\n", date_col);
    printf("Description    : %s\n", (txn->description[0] != '\0') ? txn->description : "(none)");
    print_divider('-', 45);
}

/* =========================================================================
 * Transaction Menu Actions
 * ========================================================================= */

void view_all_transactions(const TransactionList *list) {
    size_t i;
    double inc_total = 0.0;
    double exp_total = 0.0;
    char inc_str[CURRENCY_BUF_LEN];
    char exp_str[CURRENCY_BUF_LEN];
    char bal_str[CURRENCY_BUF_LEN];

    clear_screen_separator();
    print_banner("ALL TRANSACTIONS");

    if (list == NULL || list->count == 0) {
        printf("\nNo transactions found yet. Add an income or expense to get started.\n");
        return;
    }

    putchar('\n');
    print_transaction_table_header();
    for (i = 0; i < list->count; i++) {
        print_transaction_row(&list->items[i]);
        if (list->items[i].type == TXN_INCOME) {
            inc_total += list->items[i].amount;
        } else {
            exp_total += list->items[i].amount;
        }
    }
    print_divider('-', 76);

    format_currency(inc_total, inc_str, sizeof(inc_str));
    format_currency(exp_total, exp_str, sizeof(exp_str));
    format_currency(inc_total - exp_total, bal_str, sizeof(bal_str));

    printf("Total Records: %lu | Income: %s | Expenses: %s | Net: %s\n",
           (unsigned long)list->count, inc_str, exp_str, bal_str);
}

static void search_transaction_by_id(const TransactionList *list) {
    int id = 0;
    const Transaction *txn;

    if (!read_int_in_range("Enter Transaction ID to search: ", 1, 9999999, &id)) {
        return;
    }

    txn = find_transaction_by_id(list, id);
    if (txn == NULL) {
        printf("\nNo transaction found with ID %d.\n", id);
        return;
    }

    printf("\nTransaction Found:\n");
    print_transaction_details(txn);
}

static void search_transactions_by_keyword(const TransactionList *list) {
    char keyword[TITLE_LEN];
    char key_upper[TITLE_LEN];
    size_t i;
    int matches = 0;

    if (!read_non_empty_string("Enter keyword (title/source/description): ",
                               keyword, sizeof(keyword))) {
        return;
    }
    to_uppercase_str(keyword, key_upper, sizeof(key_upper));

    putchar('\n');
    for (i = 0; i < list->count; i++) {
        char title_upper[TITLE_LEN];
        char desc_upper[DESC_LEN];
        to_uppercase_str(list->items[i].title, title_upper, sizeof(title_upper));
        to_uppercase_str(list->items[i].description, desc_upper, sizeof(desc_upper));

        if (strstr(title_upper, key_upper) != NULL ||
            strstr(desc_upper, key_upper) != NULL) {
            if (matches == 0) {
                print_transaction_table_header();
            }
            print_transaction_row(&list->items[i]);
            matches++;
        }
    }

    if (matches == 0) {
        printf("No transactions matched keyword '%s'.\n", keyword);
    } else {
        print_divider('-', 76);
        printf("Found %d matching transaction(s).\n", matches);
    }
}

void search_transactions_menu(const TransactionList *list) {
    int choice = -1;

    clear_screen_separator();
    print_banner("SEARCH TRANSACTIONS");

    if (list == NULL || list->count == 0) {
        printf("\nNo transactions available to search.\n");
        return;
    }

    printf("\n1. Search by Transaction ID\n");
    printf("2. Search Expenses by Date\n");
    printf("3. Search Expenses by Category\n");
    printf("4. Search All by Keyword\n");
    printf("0. Back to Main Menu\n\n");

    if (!read_int_in_range("Enter search option: ", 0, 4, &choice)) {
        return;
    }

    switch (choice) {
        case 1:
            search_transaction_by_id(list);
            break;
        case 2:
            search_expenses_by_date(list);
            break;
        case 3:
            search_expenses_by_category(list);
            break;
        case 4:
            search_transactions_by_keyword(list);
            break;
        case 0:
            return;
        default:
            printf("Invalid search option.\n");
            break;
    }
}

void delete_transaction_menu(TransactionList *list) {
    int id = 0;
    int idx;
    Transaction backup;

    clear_screen_separator();
    print_banner("DELETE TRANSACTION");

    if (list == NULL || list->count == 0) {
        printf("\nNo transactions available to delete.\n");
        return;
    }

    putchar('\n');
    print_transaction_table_header();
    {
        size_t i;
        for (i = 0; i < list->count; i++) {
            print_transaction_row(&list->items[i]);
        }
    }
    print_divider('-', 76);

    if (!read_int_in_range("\nEnter Transaction ID to delete (or 0 to cancel): ",
                           0, 9999999, &id)) {
        return;
    }

    if (id == 0) {
        printf("Deletion cancelled.\n");
        return;
    }

    idx = find_transaction_index_by_id(list, id);
    if (idx < 0) {
        printf("Error: No transaction found with ID %d.\n", id);
        return;
    }

    printf("\nSelected Transaction:\n");
    print_transaction_details(&list->items[idx]);

    if (!read_confirmation("Are you sure you want to delete this transaction? (y/n): ")) {
        printf("Deletion cancelled.\n");
        return;
    }

    backup = list->items[idx];
    if (!remove_transaction_by_index(list, (size_t)idx)) {
        printf("Error: Failed to remove transaction.\n");
        return;
    }

    if (!save_transactions(list, TRANSACTIONS_FILE)) {
        /* Restore in memory if disk save failed */
        add_transaction_record(list, &backup);
        printf("Error: Could not update data file. Deletion was reverted.\n");
        return;
    }

    printf("\nSuccess: Transaction ID %d deleted and saved permanently.\n", id);
}
