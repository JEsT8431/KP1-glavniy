#ifndef PROCESSING_H
#define PROCESSING_H

#include <stdio.h>

typedef enum {
    STATE_NORMAL,
    STATE_ALARM
} State;

typedef struct {
    double mean;
    double median;
    double variance;
    double stddev;
    double min_q;
    double max_q;
    int count;
} Stats;


double get_q(double x);


State check_control(double q, double* s_current, double q0, double smax, int* alarm_already);


void update_stats_streaming(Stats* s, double q);


void finalize_stats(Stats* s, const double* q_values, int n);


void print_stats(const Stats* s);


int input_settings(double* q0, double* smax);

#endif