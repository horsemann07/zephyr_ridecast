/* Minimal RideCast protocol status definitions used by rc_protocol.h.
 * If your repository already has a richer rc_err_sts.h, keep that file and
 * make sure these five identifiers exist with RC_OK equal to zero.
 */
#ifndef RC_ERR_STS_H
#define RC_ERR_STS_H

typedef enum
{
    RC_OK = 0,
    RC_ERR_INVALID_ARG = -1,
    RC_ERR_INVALID_LENGTH = -2,
    RC_ERR_CRC_MISMATCH = -3,
    RC_ERR_UNSUPPORTED_VERSION = -4
} rc_err_sts_t;

#endif /* RC_ERR_STS_H */
