#include "options.h"

static struct option long_options[] = {
    { .name = "barbers",   .has_arg = required_argument, .flag = NULL, .val = 'b' },
    { .name = "customers", .has_arg = required_argument, .flag = NULL, .val = 'c' },
    { .name = "cut_time",  .has_arg = required_argument, .flag = NULL, .val = 't' },
    { .name = "help",      .has_arg = no_argument,       .flag = NULL, .val = 'h' },
    { 0, 0, 0, 0 }
};

static void usage(int code) {
    FILE *out = (code == 0) ? stdout : stderr;
    fprintf(
        out,
        "Usage: barber [OPTION]\n"
        "Options:\n"
        "  -b n, --barbers=<n>:   number of barber threads (> 0)\n"
        "  -c n, --customers=<n>: number of customer threads (> 0)\n"
        "  -t n, --cut_time=<n>:  haircut time in milliseconds (>= 0)\n"
        "  -h, --help:            this message\n\n"
    );
    exit(code);
}

static int get_int(const char *arg, int *value) {
    char *end;
    long parsed;

    if (arg == NULL || *arg == '\0') {
        return 0;
    }

    errno = 0;
    parsed = strtol(arg, &end, 10);
    if (errno == ERANGE || end == arg || *end != '\0'
        || parsed < INT_MIN || parsed > INT_MAX) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

static int handle_options(int argc, char **argv, struct options *opt) {
    while (1) {
        int option_index = 0;
        int c = getopt_long(argc, argv, "ht:c:b:", long_options, &option_index);
        if (c == -1) {
            break;
        }

        switch (c) {
        case 't':
            if (!get_int(optarg, &opt->cut_time) || opt->cut_time < 0) {
                fprintf(stderr, "'%s': is not a valid integer (>= 0)\n", optarg);
                usage(3);
            }
            break;

        case 'b':
            if (!get_int(optarg, &opt->barbers) || opt->barbers <= 0) {
                fprintf(stderr, "'%s': is not a valid integer (> 0)\n", optarg);
                usage(3);
            }
            break;

        case 'c':
            if (!get_int(optarg, &opt->customers) || opt->customers <= 0) {
                fprintf(stderr, "'%s': is not a valid integer (> 0)\n", optarg);
                usage(3);
            }
            break;

        case 'h':
            usage(0);
            break;

        case '?':
            usage(1);
            break;

        default:
            fprintf(stderr, "?? getopt returned character code 0%o ??\n", c);
            usage(1);
        }
    }
    return 0;
}

int read_options(int argc, char **argv, struct options *opt) {
    handle_options(argc, argv, opt);

    if (argc - optind != 0) {
        fprintf(stderr, "Too many arguments\n\n");
        while (optind < argc) {
            fprintf(stderr, "'%s' ", argv[optind++]);
        }
        fprintf(stderr, "\n");
        usage(2);
    }

    return 0;
}