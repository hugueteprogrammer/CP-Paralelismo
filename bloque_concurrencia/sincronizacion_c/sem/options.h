#ifndef OPTIONS_H
#define OPTIONS_H
#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

struct options {
    int barbers;
    int customers;
    int cut_time; /* tiempo de corte en milisegundos */
};

int read_options(int argc, char **argv, struct options *opt);

#endif