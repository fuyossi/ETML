/*
 * __/\\\\\\\\\\\\\\\__/\\\\\\\\\\\\\\\__/\\\\____________/\\\\__/\\\_____________
 *  _\/\\\///////////__\///////\\\/////__\/\\\\\\________/\\\\\\_\/\\\_____________
 *   _\/\\\___________________\/\\\_______\/\\\//\\\____/\\\//\\\_\/\\\_____________
 *    _\/\\\\\\\\\\\___________\/\\\_______\/\\\\///\\\/\\\/_\/\\\_\/\\\_____________
 *     _\/\\\///////____________\/\\\_______\/\\\__\///\\\/___\/\\\_\/\\\_____________
 *      _\/\\\___________________\/\\\_______\/\\\____\///_____\/\\\_\/\\\_____________
 *       _\/\\\___________________\/\\\_______\/\\\_____________\/\\\_\/\\\_____________
 *        _\/\\\\\\\\\\\\\\\_______\/\\\_______\/\\\_____________\/\\\_\/\\\\\\\\\\\\\\\_
 *         _\///////////////________\///________\///______________\///__\///////////////__
 *
 * ETML (Easy Text Markup Language) Compiler v1.0.0
 * Copyright (c) 2027 fuyossi
 * Released under the MIT license
 * https://opensource.org/license/mit
 */

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

bool is_debug = false;               // デバッグモード
const char *input_file_path = NULL;  // 入力ファイルパス
const char *output_file_path = NULL; // 出力ファイルパス

// ロガー
// type: 情報: 1; 注意: 2; エラー: 3; デバッグ: 0;
void log_msg(const int type, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    switch (type)
    {
    case 1:
        // 情報
        printf("\x1b[36metml: [INFO] ");
        vprintf(fmt, args);
        printf("\x1b[0m\n");
        break;
    case 2:
        // 注意
        printf("\x1b[33metml: [WARN] ");
        vprintf(fmt, args);
        printf("\x1b[0m\n");
        break;
    case 3:
        // 警告
        fprintf(stderr, "\x1b[31metml: [ERROR] ");
        vfprintf(stderr, fmt, args);
        fprintf(stderr, "\x1b[0m\n");
        break;
    case 0:
        // デバッグ
        if (is_debug)
        {
            fprintf(stderr, "\x1b[32metml: [DEBUG] ");
            vfprintf(stderr, fmt, args);
            fprintf(stderr, "\x1b[0m\n");
        }
        break;
    default:
        printf("\x1b[36metml: [INFO] ");
        vprintf(fmt, args);
        printf("\x1b[0m\n");
        break;
    }
    va_end(args);
}

// 変数チェッカー
// mallocなどで動的にメモリ空間を確保したときに、その変数がNULLかどうか (メモリ不足でメモリ空間が確保できなかったかどうか) を確認する
void check_var(void *var)
{
    if (var == NULL)
    {
        log_msg(3, "Memory allocation failed. Insufficient memory.");
        exit(1);
    }
}

// ファイル読み込み
char *read_file(const char *const path)
{
    // ファイルを開く
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
    {
        log_msg(3, "Cannot open the file \"%s\": %s", path, strerror(errno));
        exit(1);
    }

    // ファイルの長さを調べる
    if (fseek(fp, 0, SEEK_END) == -1)
    {
        log_msg(3, "\"%s\": fseek: %s", path, strerror(errno));
        exit(1);
    }
    size_t size = ftell(fp);
    if (fseek(fp, 0, SEEK_SET) == -1)
    {
        log_msg(3, "\"%s\": fseek: %s", path, strerror(errno));
        exit(1);
    }

    // ファイル内容を読み込む
    char *buf = calloc(1, size + 1);
    fread(buf, size, 1, fp);

    // ファイルが必ず"\0"で終わっているようにする
    buf[size] = '\0';
    fclose(fp);
    return buf;
}

// ファイル書き込み
void write_file(const char *const path, const char *const output_content)
{
    FILE *fp = fopen(path, "w");

    if (fp == NULL)
    {
        log_msg(3, "Cannot open the file \"%s\": %s", path, strerror(errno));
        exit(1);
    }

    fputs(output_content, fp);

    if (fclose(fp) != 0)
    {
        log_msg(3, "Cannot write HTML to the file \"%s\": %s", path, strerror(errno));
        exit(1);
    }
}

// トークンの種類
typedef enum
{
    TK_COMMAND,     // コマンド
    TK_END_COMMAND, // 終了コマンド
    TK_ARG,         // コマンドの引数
    TK_TEXT,        // 文章
    TK_EOF,         // 入力の終わりを表すトークン
} TokenKind;

typedef struct Token Token;

// トークン型
struct Token
{
    TokenKind kind; // トークンの型
    Token *next;    // 次の入力トークン
    char *str;      // トークン文字列
    int len;        // トークン文字列の長さ
};

// 現在着目しているトークン
const Token *token;

// トークンの種類がTK_EOFかどうか
bool at_eof()
{
    return token->kind == TK_EOF;
}

// 新しいトークンを作成してcurに繋げる
Token *new_token(TokenKind kind, Token *cur, char *str)
{
    Token *tok = calloc(1, sizeof(Token));
    check_var(tok);
    tok->kind = kind;
    tok->str = str;
    cur->next = tok;
    log_msg(0, "New token created. Memory address: \"%p\".", cur->next);
    return tok;
}

// 入力文字列pをトークナイズしてそれを返す
Token *tokenize(char *p)
{
    Token head;
    head.next = NULL;
    Token *cur = &head;

    bool is_command = false;        // 今の文字がコマンドかどうか
    bool is_end_command = false;    // 今の文字が終了コマンドかどうか
    bool is_first_command = false;  // 今の文字がコマンド・終了コマンドの一番最初の文字かどうか
    int etml_command_length = 0;    // コマンド・終了コマンドの長さ
    bool is_argument = false;       // 今の文字が引数かどうか
    bool is_first_argument = false; // 今の文字が引数の一番最初の文字かどうか
    int etml_argument_length = 0;   // 引数の長さ
    bool is_text = false;           // 今の文字がテキストかどうか
    bool is_first_text = true;      // 今の文字がテキストの一番最初の文字かどうか
    int etml_text_length = 0;       // テキストの長さ

    while (*p)
    {
        log_msg(0, "Tokenizing \"%c\". Memory address: \"%p\".", *p, p);
        // 改行をスキップ
        if (*p == '\r')
        {
            log_msg(0, "Skipping tokinize \"\\r\", because it's line break. Memory address: \"%p\".", *p, p);
            // コマンドの直後の場合
            if (is_command)
            {
                is_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // 終了コマンドの直後の場合
            if (is_end_command)
            {
                is_end_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            p++;
            continue;
        }
        if (*p == '\n')
        {
            log_msg(0, "Skipping tokinize \"\\n\", because it's line break. Memory address: \"%p\".", *p, p);
            // コマンドの直後の場合
            if (is_command)
            {
                is_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // 終了コマンドの直後の場合
            if (is_end_command)
            {
                is_end_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            p++;
            continue;
        }

        // 空白文字をスキップ
        if ((!is_command || !is_end_command || !is_argument) && isspace(*p))
        {
            log_msg(0, "Skipping tokinize \"%c\", because it's space. Memory address: \"%p\".", *p, p);
            p++;
            continue;
        }

        // スラッシュ
        if (*p == '/' && !is_argument)
        {
            log_msg(0, "\"%c\" is a slash so it will not be tokenized. Memory address: \"%p\".", *p, p);
            // コマンドの直後の場合
            if (is_command)
            {
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // 終了コマンドの直後の場合
            if (is_end_command)
            {
                is_end_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // テキストの直後の場合
            if (is_text)
            {
                is_text = false;
                is_first_text = true;
                log_msg(0, "Token length: %d.", etml_text_length);
                cur->len = etml_text_length;
                etml_text_length = 0;
            }
            is_command = true;
            is_first_command = true;
            p++;
            continue;
        }

        // バックスラッシュ
        if (*p == '\\' && !is_argument)
        {
            log_msg(0, "\"%c\" is an backslash so it will not be tokenized. Memory address: \"%p\".", *p, p);
            // コマンドの直後の場合
            if (is_command)
            {
                is_command = false;
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // 終了コマンドの直後の場合
            if (is_end_command)
            {
                log_msg(0, "Token length: %d.", etml_command_length);
                cur->len = etml_command_length;
                etml_command_length = 0;
            }
            // テキストの直後の場合
            if (is_text)
            {
                is_text = false;
                is_first_text = true;
                log_msg(0, "Token length: %d.", etml_text_length);
                cur->len = etml_text_length;
                etml_text_length = 0;
            }
            is_end_command = true;
            is_first_command = true;
            p++;
            continue;
        }

        // 波括弧
        if (*p == '{' && is_command)
        {
            log_msg(0, "\"%c\" is a curly brackets so it will not be tokenized. Memory address: \"%p\".", *p, p);
            is_command = false;
            is_argument = true;
            is_first_argument = true;
            log_msg(0, "Token length: %d.", etml_command_length);
            cur->len = etml_command_length;
            etml_command_length = 0;
            p++;
            continue;
        }

        // 波括弧閉じる
        if (*p == '}' && is_argument)
        {
            log_msg(0, "\"%c\" is a curly brackets so it will not be tokenized. Memory address: \"%p\".", *p, p);
            is_argument = false;
            if (is_first_argument)
            {
                // 波括弧の中に何も文字がない場合
                is_first_argument = false;
            }
            else
            {
                log_msg(0, "Token length: %d.", etml_argument_length);
                cur->len = etml_argument_length;
                etml_argument_length = 0;
            }

            p++;

            continue;
        }

        // コマンド (1文字目)
        if (is_command && is_first_command)
        {
            log_msg(0, "\"%c\" is a type of command. Memory address: \"%p\".", *p, p);
            cur = new_token(TK_COMMAND, cur, p++);
            is_first_command = false;
            etml_command_length = 1;
            continue;
        }

        // コマンド
        if (is_command)
        {
            log_msg(0, "\"%c\" is a type of command. Memory address: \"%p\".", *p, p);
            etml_command_length++;
            p++;
            continue;
        }

        // 終了コマンド (1文字目)
        if (is_end_command && is_first_command)
        {
            log_msg(0, "\"%c\" is a type of end-command. Memory address: \"%p\".", *p, p);
            cur = new_token(TK_END_COMMAND, cur, p++);
            is_first_command = false;
            etml_command_length = 1;
            continue;
        }

        // 終了コマンド
        if (is_end_command)
        {
            log_msg(0, "\"%c\" is a type of end-command. Memory address: \"%p\".", *p, p);
            etml_command_length++;
            p++;
            continue;
        }

        // 引数 (1文字目)
        if (is_argument && is_first_argument)
        {
            log_msg(0, "\"%c\" is a type of argument. Memory address: \"%p\".", *p, p);
            cur = new_token(TK_ARG, cur, p++);
            is_first_argument = false;
            etml_argument_length = 1;
            continue;
        }

        // 引数
        if (is_argument)
        {
            log_msg(0, "\"%c\" is a type of argument. Memory address: \"%p\".", *p, p);
            etml_argument_length++;
            p++;
            continue;
        }

        // テキスト (1文字目)
        if (is_first_text)
        {
            log_msg(0, "\"%c\" is a type of text. Memory address: \"%p\".", *p, p);
            cur = new_token(TK_TEXT, cur, p++);
            is_text = true;
            is_first_text = false;
            etml_text_length = 1;
            continue;
        }

        // テキスト
        log_msg(0, "\"%c\" is a type of text. Memory address: \"%p\".", *p, p);
        etml_text_length++;
        p++;
    }

    // コマンドで終わった場合
    if (is_command)
    {
        is_command = false;
        log_msg(0, "Token length: %d.", etml_command_length);
        cur->len = etml_command_length;
        etml_command_length = 0;
    }

    // 終了コマンドで終わった場合
    if (is_end_command)
    {
        is_end_command = false;
        log_msg(0, "Token length: %d.", etml_command_length);
        cur->len = etml_command_length;
        etml_command_length = 0;
    }

    // テキストで終わった場合
    if (is_text)
    {
        is_text = false;
        is_first_text = true;
        log_msg(0, "Token length: %d.", etml_text_length);
        cur->len = etml_text_length;
        etml_text_length = 0;
    }

    // 一番最後の場合
    log_msg(0, "Memory address \"%p\" is the end of user-input argument.", p);
    new_token(TK_EOF, cur, p);
    return head.next;
}

// トークンの文字列を読む
char *read_token_str(const char *str, const size_t len)
{
    log_msg(0, "Reading address \"%p\" with length %zu.", str, len);
    char *token_str = calloc(len + 1, sizeof(char));
    check_var(token_str);
    memcpy(token_str, str, len);
    token_str[len] = '\0';
    log_msg(0, "Readed token string: \"%s\".", token_str);

    return token_str;
}

// Char *型の変数に追加で文字列を代入する
// 文字列と文字列を合体し変数に代入する
// この関数を使う変数はNULLで定義し1回この関数で""を代入しないといけない
// 変数を""に戻す場合はreset_var関数を使う
char *append_string(char *dest, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);

    va_list args_copy;
    va_copy(args_copy, args);

    const size_t dest_len = dest ? strlen(dest) : 0;
    const size_t len = vsnprintf(NULL, 0, fmt, args_copy);
    va_end(args_copy);
    if (len < 0)
    {
        va_end(args);
        log_msg(3, "len is less than 0 at append_string.");
        exit(1);
    }
    const size_t new_size = dest_len + len + 1;
    log_msg(0, "Previous variable length: %zu.", dest_len);
    log_msg(0, "String length: %zu.", len);
    log_msg(0, "New variable length: %zu.", new_size);

    // 領域を拡大（dest が NULL のときは malloc と同等の動作）
    char *temp = realloc(dest, new_size);
    check_var(temp);
    log_msg(0, "Temp veriable address: \"%p\".", temp);
    dest = temp;

    // 初回の場合は空文字で初期化しておく
    if (dest_len == 0)
    {
        dest[0] = '\0';
    }

    // 末尾に追加
    vsnprintf(dest + dest_len, len + 1, fmt, args);
    va_end(args);
    log_msg(0, "New memory address: \"%p\".", dest);
    return dest;
}

// append_string関数を使っている変数を""に戻す
void reset_var(char **str_ptr)
{
    if (str_ptr == NULL || *str_ptr == NULL)
    {
        log_msg(3, "Invalid pointer."); // 無効なポインタ
        exit(1);
    }

    // 1バイト ('\0' 用) にサイズを縮小
    char *temp = realloc(*str_ptr, 1);
    check_var(temp);

    // 新しいアドレス（移動している可能性を考慮）を反映
    *str_ptr = temp;
    log_msg(0, "New memory address: \"%p\".", *str_ptr);

    // 先頭を終端文字にして空文字列にする
    (*str_ptr)[0] = '\0';

    return;
}

// HTMLのheadに出力するための変数
char *html_lang = NULL;
char *html_title = NULL;
char *html_description = NULL;
char *html_viewport = NULL;

char *etml_command = NULL; // ETMLのコマンド
char *etml_arg = NULL;     // ETMLの引数

const Token *first_token = NULL; // 一番最初のトークン

bool head_command_lookup_done = false; // headのコマンドのlookupが終わったかどうか

const Token *body_token = NULL; // bodyコマンドのトークン

// 2つの文字列が同じかどうか
bool is_same_str(const char *str1, const char *str2)
{
    if (strcmp(str1, str2) == 0)
    {
        return true;
    }

    return false;
}

// headのコマンドをlookupする
void head_command_lookup()
{
    if (is_same_str(etml_command, "lang"))
    {
        if (is_same_str(etml_arg, ""))
        {
            log_msg(3, "Argument is required at lang command but no argument found.");
            exit(1);
        }
        reset_var(&html_lang);
        html_lang = append_string(html_lang, etml_arg);
    }

    if (is_same_str(etml_command, "title"))
    {
        if (!is_same_str(etml_arg, ""))
        {
            html_title = append_string(html_title, etml_arg);
        }
    }

    if (is_same_str(etml_command, "description"))
    {
        html_description = append_string(html_description, "");
        html_description = append_string(html_description, etml_arg);
    }

    if (is_same_str(etml_command, "viewport"))
    {
        html_viewport = append_string(html_viewport, "");
        if (is_same_str(etml_arg, ""))
        {
            html_viewport = append_string(html_viewport, "width=device-width,initial-scale=1");
        }
        else
        {
            html_viewport = append_string(html_viewport, etml_arg);
        }
    }

    if (is_same_str(etml_command, "body"))
    {
        body_token = token;
        head_command_lookup_done = true;
    }

    reset_var(&etml_command);
    reset_var(&etml_arg);
}

// ヘルプを表示する
void show_help()
{
    printf("Usage: etml[.exe] [options]\n");
    printf("  -f, --file     Specify the input ETML file path\n");
    printf("  -o, --output   Specify the output HTML file path\n");
    printf("  -V, --version  Show version info\n");
    printf("  -h, --help     Show this help\n");
    printf("  -d, --debug    Enable debug mode\n");
}

int main(int argc, char *argv[])
{
    if (argc == 1)
    {
        log_msg(3, "No input file path and output file path argument.");
        show_help();
        return 1;
    }
    for (int i = 1; i < argc; i++)
    {
        if (is_same_str(argv[i], "-V") || is_same_str(argv[i], "--version"))
        {
            printf("ETML (Easy Text Markup Language) Compiler v1.0.0\n");
            printf("Please check the newest version at https://github.com/fuyossi/ETML/releases\n");
            printf("Copyright (c) 2027 fuyossi\n");
            printf("Released under the MIT license\n");
            printf("https://opensource.org/license/mit\n");
            return 0;
        }
        if (is_same_str(argv[i], "-h") || is_same_str(argv[i], "--help"))
        {
            show_help();
            return 0;
        }
        if (is_same_str(argv[i], "-d") || is_same_str(argv[i], "--debug"))
        {
            is_debug = true;
            continue;
        }
        if (is_same_str(argv[i], "-f") || is_same_str(argv[i], "--file"))
        {
            if (i + 1 >= argc)
            {
                log_msg(3, "-f or --file argument requires the input file path.");
                show_help();
                return 1;
            }

            input_file_path = argv[++i];
            continue;
        }
        if (is_same_str(argv[i], "-o") || is_same_str(argv[i], "--output"))
        {
            if (i + 1 >= argc)
            {
                log_msg(3, "-o or --output argument requires the output file path.");
                show_help();
                return 1;
            }

            output_file_path = argv[++i];
            continue;
        }
        log_msg(3, "Unknown option: %s", argv[i]);
        show_help();
        return 1;
    }

    if (input_file_path == NULL)
    {
        log_msg(3, "No input file path argument.");
        show_help();
        return 1;
    }
    if (output_file_path == NULL)
    {
        log_msg(3, "No output file path argument.");
        show_help();
        return 1;
    }

    printf("\x1b[32m__/\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\__/\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\__/\\\\\\\\____________/\\\\\\\\__/\\\\\\_____________        \n");
    printf(" _\\/\\\\\\///////////__\\///////\\\\\\/////__\\/\\\\\\\\\\\\________/\\\\\\\\\\\\_\\/\\\\\\_____________       \n");
    printf("  _\\/\\\\\\___________________\\/\\\\\\_______\\/\\\\\\//\\\\\\____/\\\\\\//\\\\\\_\\/\\\\\\_____________      \n");
    printf("   _\\/\\\\\\\\\\\\\\\\\\\\\\___________\\/\\\\\\_______\\/\\\\\\\\///\\\\\\/\\\\\\/_\\/\\\\\\_\\/\\\\\\_____________     \n");
    printf("    _\\/\\\\\\///////____________\\/\\\\\\_______\\/\\\\\\__\\///\\\\\\/___\\/\\\\\\_\\/\\\\\\_____________    \n");
    printf("     _\\/\\\\\\___________________\\/\\\\\\_______\\/\\\\\\____\\///_____\\/\\\\\\_\\/\\\\\\_____________   \n");
    printf("      _\\/\\\\\\___________________\\/\\\\\\_______\\/\\\\\\_____________\\/\\\\\\_\\/\\\\\\_____________  \n");
    printf("       _\\/\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\_______\\/\\\\\\_______\\/\\\\\\_____________\\/\\\\\\_\\/\\\\\\\\\\\\\\\\\\\\\\\\\\\\\\_ \n");
    printf("        _\\///////////////________\\///________\\///______________\\///__\\///////////////__\n");
    printf("\n");
    printf("ETML (Easy Text Markup Language) Compiler v1.0.0\x1b[39m\n");
    printf("\n");

    char answer[16];
    log_msg(2, "Converted HTML will be saved at \"%s\". If there has a file, it will be overwritten.", output_file_path);
    printf("Do you want to continue? (y/n): ");
    if (fgets(answer, sizeof(answer), stdin) == NULL)
    {
        log_msg(3, "Invalid answer.");
        exit(1);
    }

    if (answer[0] != 'y' && answer[0] != 'Y')
    {
        log_msg(1, "Compile cancelled by user.");
        exit(0);
    }

    log_msg(1, "Reading the file \"%s\".", input_file_path);

    char *input_file_content = read_file(input_file_path);

    log_msg(1, "Compiling to HTML...");

    clock_t start, end;
    double elapsed;
    start = clock();

    // トークナイズする
    token = tokenize(input_file_content);

    first_token = token;

    html_lang = append_string(html_lang, "");
    html_title = append_string(html_title, "");

    html_lang = append_string(html_lang, "en");

    etml_command = append_string(etml_command, "");
    etml_arg = append_string(etml_arg, "");

    while (!at_eof())
    {
        if (head_command_lookup_done)
        {
            break;
        }

        if (token->kind == TK_COMMAND)
        {
            log_msg(0, "Reading the token type of TK_COMMAND. Token length: %d.", token->len);
            log_msg(0, "Adding string \"%s\".", read_token_str(token->str, token->len));
            etml_command = append_string(etml_command, read_token_str(token->str, token->len));
            const Token *next_token = token->next;
            if (next_token->kind != TK_ARG)
            {
                head_command_lookup();
            }
            token = token->next;

            continue;
        }

        if (token->kind == TK_ARG)
        {
            log_msg(0, "Reading the token type of TK_ARG. Token length: %d.", token->len);
            log_msg(0, "Adding string \"%s\".", read_token_str(token->str, token->len));
            etml_arg = append_string(etml_arg, read_token_str(token->str, token->len));
            head_command_lookup();
            token = token->next;

            continue;
        }

        token = token->next;
    }

    if (!head_command_lookup_done)
    {
        log_msg(3, "Body command not found.");
        exit(1);
    }

    token = first_token;

    char *output_html = NULL;

    output_html = append_string(output_html, "");

    output_html = append_string(output_html, "<!DOCTYPE html>\n");
    output_html = append_string(output_html, "<html lang=\"%s\">\n", html_lang);
    output_html = append_string(output_html, "\n");
    output_html = append_string(output_html, "<head>\n");
    output_html = append_string(output_html, "    <meta charset=\"utf-8\">\n");
    output_html = append_string(output_html, "    <title>%s</title>\n", html_title);
    if (html_description != NULL)
    {
        output_html = append_string(output_html, "    <meta name=\"description\" content=\"%s\">\n", html_description);
    }
    if (html_viewport != NULL)
    {
        output_html = append_string(output_html, "    <meta name=\"viewport\" content=\"%s\">\n", html_viewport);
    }
    if (token != body_token)
    {
        while (token != body_token)
        {
            if (token->kind == TK_TEXT)
            {
                log_msg(0, "Reading the token type of TK_TEXT. Token length: %d.", token->len);
                output_html = append_string(output_html, "%s\n", read_token_str(token->str, token->len));
            }
            token = token->next;
        }
    }
    output_html = append_string(output_html, "</head>\n");
    output_html = append_string(output_html, "\n");
    token = body_token;
    while (!at_eof())
    {
        if (token->kind == TK_COMMAND)
        {
            log_msg(0, "Reading the token type of TK_COMMAND. Token length: %d.", token->len);
            output_html = append_string(output_html, "<%s>\n", read_token_str(token->str, token->len));
            token = token->next;

            continue;
        }

        if (token->kind == TK_END_COMMAND)
        {
            log_msg(0, "Reading the token type of TK_END_COMMAND. Token length: %d.", token->len);
            output_html = append_string(output_html, "</%s>\n", read_token_str(token->str, token->len));
            token = token->next;

            continue;
        }

        log_msg(0, "Reading the token type of TK_TEXT. Token length: %d.", token->len);
        output_html = append_string(output_html, "%s\n", read_token_str(token->str, token->len));
        token = token->next;
    }
    output_html = append_string(output_html, "\n");
    output_html = append_string(output_html, "</html>\n");

    end = clock();
    elapsed = (double)(end - start) / CLOCKS_PER_SEC;

    write_file(output_file_path, output_html);

    log_msg(1, "Done! Elapsed: %.3f s.", elapsed);

    return 0;
}