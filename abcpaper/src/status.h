/* status.h — what abcp computes and what it only describes (shared by abcp and abcview).
 * Each row: section, item, status.  The status begins with COMPUTED, COUNTED, TESTED,
 * DESCRIBED or IMPORTED (a theorem of a companion preprint, not computable here). */
#ifndef ABCP_STATUS_H
#define ABCP_STATUS_H
extern const char *const abcp_status[][3];
extern const int abcp_nstatus;
#endif
