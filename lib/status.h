/*
 * status.h - Common return codes shared by drivers and libraries.
 */
#ifndef STATUS_H
#define STATUS_H

typedef enum {
    STATUS_OK          = 0,
    STATUS_ERROR       = -1,  /* generic / bus error */
    STATUS_TIMEOUT     = -2,
    STATUS_NACK        = -3,  /* I2C device did not acknowledge */
    STATUS_BUSY        = -4,
    STATUS_INVALID_ARG = -5,
    STATUS_NO_DEVICE   = -6,  /* device answered with an unexpected ID */
    STATUS_NO_DATA     = -7,  /* no valid measurement available */
} status_t;

static inline const char *status_str(status_t status)
{
    switch (status) {
    case STATUS_OK:          return "ok";
    case STATUS_ERROR:       return "error";
    case STATUS_TIMEOUT:     return "timeout";
    case STATUS_NACK:        return "nack";
    case STATUS_BUSY:        return "busy";
    case STATUS_INVALID_ARG: return "invalid argument";
    case STATUS_NO_DEVICE:   return "no device";
    case STATUS_NO_DATA:     return "no data";
    default:                 return "unknown";
    }
}

#endif /* STATUS_H */
