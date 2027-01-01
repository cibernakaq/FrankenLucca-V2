/* SPDX-License-Identifier: Apache-2.0 */
/* Optional runtime MTS-ESP (0BSD) dynamic microtuning client ABI (zero OS headers). */

#ifndef FL_V2_MTS_ESP_H
#define FL_V2_MTS_ESP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct fl_mts_client fl_mts_client_t;

/** Core API `fl_mts_client_open` (see header contract & docs/ACADEMIC_REFERENCES.md). */
fl_mts_client_t *fl_mts_client_open(void);
void             fl_mts_client_close(fl_mts_client_t *client);
int              fl_mts_client_has_master(const fl_mts_client_t *client);
/** Core API `fl_mts_client_fill_table` (see header contract & docs/ACADEMIC_REFERENCES.md). */
int              fl_mts_client_fill_table(const fl_mts_client_t *client,
                                          double out_freq_hz[128],
                                          char *out_name, size_t name_cap);

#ifdef __cplusplus
}
#endif

#endif /* FL_V2_MTS_ESP_H */
