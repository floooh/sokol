//------------------------------------------------------------------------------
//  sokol-args-test.c
//
//  LLM maintained.
//------------------------------------------------------------------------------
#define SOKOL_IMPL
#include "sokol_args.h"
#include "utest.h"

#define T(b) EXPECT_TRUE(b)
#define TSTR(s0, s1) EXPECT_TRUE(0 == strcmp(s0,s1))
#define NUM_ARGS(x) (sizeof(x)/sizeof(void*))

static char* argv_0[] = { "exe_name " };
UTEST(sokol_args, init_shutdown) {
    sargs_setup(&(sargs_desc){0});
    T(sargs_isvalid());
    T(_sargs.max_args == _SARGS_MAX_ARGS_DEF);
    T(_sargs.args);
    T(_sargs.buf_size == _SARGS_BUF_SIZE_DEF);
    T(_sargs.buf_pos == 1);
    T(_sargs.buf);
    T(sargs_num_args() == 0);
    TSTR(sargs_key_at(0), "");
    TSTR(sargs_value_at(0), "");
    sargs_shutdown();
    T(!sargs_isvalid());
    T(0 == _sargs.args);
    T(0 == _sargs.buf);
}

UTEST(sokol_args, no_args) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_0),
        .argv = argv_0
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 0);
    TSTR(sargs_key_at(0), "");
    TSTR(sargs_value_at(0), "");
    T(-1 == sargs_find("bla"));
    T(!sargs_exists("bla"));
    TSTR(sargs_value("bla"), "");
    TSTR(sargs_value_def("bla", "blub"), "blub");
    sargs_shutdown();
}

static char* argv_1[] = { "exe_name", "kvp0=val0", "kvp1=val1", "kvp2=val2" };
UTEST(sokol_args, simple_args) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_1),
        .argv = argv_1,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "val0");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), "val1");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), "val1");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "val2");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "val2");
    T(_sargs.buf_pos == 31);
    sargs_shutdown();
}

static char* argv_2[] = { "exe_name", "kvp0  = val0 ", "  \tkvp1=  val1", "kvp2  = val2   "};
UTEST(sokol_args, simple_whitespace) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_2),
        .argv = argv_2
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "val0");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), "val1");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), "val1");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "val2");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "val2");
    T(_sargs.buf_pos == 31);
    sargs_shutdown();
}

static char* argv_4[] = { "exe_name", "kvp0 ", "=val0 ", "  kvp1", "=", "val1", "kvp2 \t", "= val2   "};
UTEST(sokol_args, standalone_separator) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_4),
        .argv = argv_4
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "val0");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), "val1");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), "val1");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "val2");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "val2");
    T(_sargs.buf_pos == 31);
    sargs_shutdown();
}

static char* argv_5[] = { "exe_name", "kvp0='bla bla'", "kvp1=' blub blub'", "kvp2='blob blob '"};
UTEST(sokol_args, single_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_5),
        .argv = argv_5
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "bla bla");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "bla bla");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), " blub blub");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), " blub blub");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "blob blob ");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "blob blob ");
    sargs_shutdown();
}

static char* argv_6[] = { "exe_name", "kvp0=\"bla bla\"", "kvp1=\" blub blub\"", "kvp2=\"blob blob \""};
UTEST(sokol_args, double_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_6),
        .argv = argv_6
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "bla bla");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "bla bla");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), " blub blub");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), " blub blub");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "blob blob ");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "blob blob ");
    sargs_shutdown();
}

static char* argv_7[] = { "exe_name", "kvp0='bla \"bla\"'", "kvp1=' \"blub blub\"'", "kvp2='blob \"blob\" '"};
UTEST(sokol_args, double_in_single_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_7),
        .argv = argv_7
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "bla \"bla\"");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "bla \"bla\"");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), " \"blub blub\"");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), " \"blub blub\"");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "blob \"blob\" ");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "blob \"blob\" ");
    sargs_shutdown();
}

static char* argv_8[] = { "exe_name", "kvp0=\"bla 'bla'\"", "kvp1=\" 'blub blub'\"", "kvp2=\"blob 'blob' \""};
UTEST(sokol_args, single_in_double_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_8),
        .argv = argv_8
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "bla 'bla'");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "bla 'bla'");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), " 'blub blub'");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), " 'blub blub'");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "blob 'blob' ");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "blob 'blob' ");
    sargs_shutdown();
}

static char* argv_9[] = { "exe_name", "kvp0='bla ", "bla'", "kvp1= ' blub", " blub'", "kvp2='blob blob '"};
UTEST(sokol_args, test_split_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_9),
        .argv = argv_9
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "bla bla");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "bla bla");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), " blub blub");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), " blub blub");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "blob blob ");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "blob blob ");
    sargs_shutdown();
}

static char* argv_10[] = { "exe_name", "kvp0=\\\\val0\\nval1", "kvp1=val1\\rval2", "kvp2='val2\\tval3'" };
UTEST(sokol_args, escape_sequence) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_10),
        .argv = argv_10,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    T(0 == sargs_find("kvp0"));
    TSTR(sargs_value("kvp0"), "\\val0\nval1");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_value_at(0), "\\val0\nval1");
    T(1 == sargs_find("kvp1"));
    TSTR(sargs_value("kvp1"), "val1\rval2");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), "val1\rval2");
    T(2 == sargs_find("kvp2"));
    TSTR(sargs_value("kvp2"), "val2\tval3");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_value_at(2), "val2\tval3");
    sargs_shutdown();
}

static char* argv_11[] = { "exe_name", "kvp0 kvp\\1", "kvp2 = val2", "kvp3", "kvp4=val4" };
UTEST(sokol_args, key_only_args) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_11),
        .argv = argv_11,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 5);
    T(0 == sargs_find("kvp0"));
    T(1 == sargs_find("kvp\\1"));
    T(2 == sargs_find("kvp2"));
    T(3 == sargs_find("kvp3"));
    T(4 == sargs_find("kvp4"))
    T(-1 == sargs_find("kvp5"));
    T(-1 == sargs_find("val2"));
    T(-1 == sargs_find("val4"));
    T(sargs_exists("kvp0"));
    T(sargs_exists("kvp\\1"));
    T(sargs_exists("kvp2"));
    T(sargs_exists("kvp3"));
    T(sargs_exists("kvp4"));
    T(!sargs_exists("kvp5"));
    TSTR(sargs_value("kvp0"), "");
    TSTR(sargs_value("kvp\\1"), "");
    TSTR(sargs_value("kvp2"), "val2");
    TSTR(sargs_value("kvp3"), "");
    TSTR(sargs_value("kvp4"), "val4");
    TSTR(sargs_value("kvp5"), "");
    TSTR(sargs_value_def("kvp0", "bla0"), "bla0");
    TSTR(sargs_value_def("kvp\\1", "bla1"), "bla1");
    TSTR(sargs_value_def("kvp2", "bla2"), "val2");
    TSTR(sargs_value_def("kvp3", "bla3"), "bla3");
    TSTR(sargs_value_def("kvp4", "bla4"), "val4");
    TSTR(sargs_value_def("kvp5", "bla5"), "bla5");
    TSTR(sargs_key_at(0), "kvp0");
    TSTR(sargs_key_at(1), "kvp\\1");
    TSTR(sargs_key_at(2), "kvp2");
    TSTR(sargs_key_at(3), "kvp3");
    TSTR(sargs_key_at(4), "kvp4");
    TSTR(sargs_key_at(5), "");
    TSTR(sargs_value_at(0), "");
    TSTR(sargs_value_at(1), "");
    TSTR(sargs_value_at(2), "val2");
    TSTR(sargs_value_at(3), "");
    TSTR(sargs_value_at(4), "val4");
    TSTR(sargs_value_at(5), "");
    sargs_shutdown();
}

// more args than max_args: extra args are ignored
static char* argv_12[] = { "exe_name", "kvp0 kvp1", "kvp2=val2", "kvp3", "kvp4=val4", "kvp5" };
UTEST(sokol_args, max_args_overflow) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_12),
        .argv = argv_12,
        .max_args = 4,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 4);
    T(0 == sargs_find("kvp0"));
    T(1 == sargs_find("kvp1"));
    T(2 == sargs_find("kvp2"));
    T(3 == sargs_find("kvp3"));
    T(-1 == sargs_find("kvp4"));
    T(-1 == sargs_find("kvp5"));
    TSTR(sargs_value("kvp2"), "val2");
    TSTR(sargs_value("kvp3"), "");
    TSTR(sargs_key_at(4), "");
    TSTR(sargs_value_at(4), "");
    sargs_shutdown();
}

// max_args reached in the middle of a single arg
static char* argv_13[] = { "exe_name", "kvp0=val0 kvp1=val1 kvp2=val2" };
UTEST(sokol_args, max_args_overflow_single_arg) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_13),
        .argv = argv_13,
        .max_args = 2,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 2);
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_value("kvp1"), "val1");
    T(!sargs_exists("kvp2"));
    sargs_shutdown();
}

// a separator without a key is skipped
static char* argv_14[] = { "exe_name", "=val0", "kvp1=val1", "=val2", "kvp3==val3" };
UTEST(sokol_args, stray_separator) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_14),
        .argv = argv_14,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 4);
    TSTR(sargs_key_at(0), "val0");
    TSTR(sargs_value_at(0), "");
    TSTR(sargs_key_at(1), "kvp1");
    TSTR(sargs_value_at(1), "val1");
    TSTR(sargs_key_at(2), "val2");
    TSTR(sargs_value_at(2), "");
    TSTR(sargs_key_at(3), "kvp3");
    TSTR(sargs_value_at(3), "val3");
    sargs_shutdown();
}

// counts calls into the custom allocator
typedef struct {
    int num_allocs;
    int num_frees;
    void* ptrs[8];
    int num_ptrs;
    bool unknown_free;
} alloc_stats_t;

static void* count_alloc(size_t size, void* user_data) {
    alloc_stats_t* stats = (alloc_stats_t*)user_data;
    void* ptr = malloc(size);
    stats->num_allocs++;
    if (stats->num_ptrs < 8) {
        stats->ptrs[stats->num_ptrs++] = ptr;
    }
    return ptr;
}

static void count_free(void* ptr, void* user_data) {
    alloc_stats_t* stats = (alloc_stats_t*)user_data;
    stats->num_frees++;
    bool found = false;
    for (int i = 0; i < stats->num_ptrs; i++) {
        if (stats->ptrs[i] == ptr) {
            found = true;
        }
    }
    if (!found) {
        stats->unknown_free = true;
    }
    free(ptr);
}

UTEST(sokol_args, custom_allocator) {
    alloc_stats_t stats = {0};
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_1),
        .argv = argv_1,
        .allocator = {
            .alloc_fn = count_alloc,
            .free_fn = count_free,
            .user_data = &stats,
        },
    });
    T(sargs_isvalid());
    T(stats.num_allocs == 2);
    TSTR(sargs_value("kvp1"), "val1");
    sargs_shutdown();
    T(stats.num_frees == 2);
    T(!stats.unknown_free);
}

// an escaped whitespace char does not end an unquoted value
static char* argv_15[] = { "exe_name", "kvp0=val0\\tval1", "kvp1=val1\\ val2", "kvp2=val2" };
UTEST(sokol_args, escaped_whitespace) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_15),
        .argv = argv_15,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    TSTR(sargs_value("kvp0"), "val0\tval1");
    TSTR(sargs_value("kvp1"), "val1 val2");
    TSTR(sargs_value("kvp2"), "val2");
    T(!sargs_exists("val1"));
    T(!sargs_exists("val2"));
    sargs_shutdown();
}

// an escape sequence can be the first char of a value
static char* argv_16[] = { "exe_name", "kvp0=\\tval0", "kvp1='\\tval1'", "kvp2=\"\\nval2\"", "kvp3=", "\\\\val3" };
UTEST(sokol_args, leading_escape) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_16),
        .argv = argv_16,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 4);
    TSTR(sargs_value("kvp0"), "\tval0");
    TSTR(sargs_value("kvp1"), "\tval1");
    TSTR(sargs_value("kvp2"), "\nval2");
    TSTR(sargs_value("kvp3"), "\\val3");
    sargs_shutdown();
}

// an escaped quote does not end a quoted value
static char* argv_17[] = { "exe_name", "kvp0=\"val0 \\\"bla\\\"\"", "kvp1='val1 \\'bla\\''", "kvp2=\\'val2" };
UTEST(sokol_args, escaped_quotes) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_17),
        .argv = argv_17,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    TSTR(sargs_value("kvp0"), "val0 \"bla\"");
    TSTR(sargs_value("kvp1"), "val1 'bla'");
    TSTR(sargs_value("kvp2"), "'val2");
    sargs_shutdown();
}

// a trailing backslash is dropped and does not escape the next arg
static char* argv_18[] = { "exe_name", "kvp0=val0\\", "kvp1=val1" };
UTEST(sokol_args, trailing_backslash) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_18),
        .argv = argv_18,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 2);
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_value("kvp1"), "val1");
    sargs_shutdown();
}

// a backslash in a key is not an escape
static char* argv_19[] = { "exe_name", "kvp\\0=val0" };
UTEST(sokol_args, backslash_in_key) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_19),
        .argv = argv_19,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 1);
    TSTR(sargs_key_at(0), "kvp\\0");
    TSTR(sargs_value_at(0), "val0");
    sargs_shutdown();
}

// an unterminated quoted value in the last arg is closed
static char* argv_20[] = { "exe_name", "kvp0=val0", "kvp1='val1" };
UTEST(sokol_args, unterminated_quote) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_20),
        .argv = argv_20,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 2);
    TSTR(sargs_value("kvp0"), "val0");
    TSTR(sargs_value("kvp1"), "val1");
    T(_sargs.quote == 0);
    // the zero after 'val1' is written
    T(_sargs.buf_pos == 21);
    sargs_shutdown();
}

// a single quote char in the last arg gives an empty value
static char* argv_21[] = { "exe_name", "kvp0='" };
UTEST(sokol_args, unterminated_empty_quote) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_21),
        .argv = argv_21,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 1);
    TSTR(sargs_value("kvp0"), "");
    T(_sargs.quote == 0);
    sargs_shutdown();
}

// a key-only arg has an empty value when the buffer is full
static char* argv_22[] = { "exe_name", "aaaa bbbb cccc" };
UTEST(sokol_args, buffer_full_key_only) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_22),
        .argv = argv_22,
        .buf_size = 16,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    TSTR(sargs_key_at(0), "aaaa");
    TSTR(sargs_key_at(1), "bbbb");
    // the key is truncated, the last 2 buffer bytes are not used
    TSTR(sargs_key_at(2), "ccc");
    TSTR(sargs_value_at(0), "");
    TSTR(sargs_value_at(1), "");
    TSTR(sargs_value_at(2), "");
    T(sargs_boolean("ccc"));
    TSTR(sargs_value_def("ccc", "def"), "def");
    sargs_shutdown();
}

static char* argv_23[] = { "exe_name", "kvp0=val0", "kvp1", "kvp2='val 2'" };
UTEST(sokol_args, equals) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_23),
        .argv = argv_23,
    });
    T(sargs_isvalid());
    T(sargs_equals("kvp0", "val0"));
    T(!sargs_equals("kvp0", "val"));
    T(!sargs_equals("kvp0", "val00"));
    T(!sargs_equals("kvp0", ""));
    // a key-only arg has an empty value
    T(sargs_equals("kvp1", ""));
    T(!sargs_equals("kvp1", "val1"));
    T(sargs_equals("kvp2", "val 2"));
    // a missing key has an empty value
    T(sargs_equals("kvp3", ""));
    T(!sargs_equals("kvp3", "val3"));
    sargs_shutdown();
}

static char* argv_24[] = { "exe_name", "kvp0=true", "kvp1=yes", "kvp2=on", "kvp3", "kvp4=false", "kvp5=no", "kvp6=off", "kvp7=TRUE", "kvp8=1" };
UTEST(sokol_args, boolean) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_24),
        .argv = argv_24,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 9);
    T(sargs_boolean("kvp0"));
    T(sargs_boolean("kvp1"));
    T(sargs_boolean("kvp2"));
    T(sargs_boolean("kvp3"));
    T(!sargs_boolean("kvp4"));
    T(!sargs_boolean("kvp5"));
    T(!sargs_boolean("kvp6"));
    // the compare is case-sensitive and only accepts the listed strings
    T(!sargs_boolean("kvp7"));
    T(!sargs_boolean("kvp8"));
    // a missing key is false
    T(!sargs_boolean("kvp9"));
    sargs_shutdown();
}

UTEST(sokol_args, index_out_of_range) {
    sargs_setup(&(sargs_desc){
        .argc = NUM_ARGS(argv_1),
        .argv = argv_1,
    });
    T(sargs_isvalid());
    T(sargs_num_args() == 3);
    TSTR(sargs_key_at(-1), "");
    TSTR(sargs_value_at(-1), "");
    TSTR(sargs_key_at(3), "");
    TSTR(sargs_value_at(3), "");
    TSTR(sargs_key_at(16), "");
    TSTR(sargs_value_at(16), "");
    sargs_shutdown();
}
