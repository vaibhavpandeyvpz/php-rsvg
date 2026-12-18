/*
  +----------------------------------------------------------------------+
  | RSVG PHP extension                                                   |
  +----------------------------------------------------------------------+
*/

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "php_rsvg.h"
#include "zend_exceptions.h"
#include "ext/standard/info.h"
#include "librsvg/rsvg.h"
#include "librsvg/rsvg-cairo.h"
#include "cairo-ps.h"
#include "cairo-pdf.h"
#include "cairo-svg.h"
#include <stdint.h>

#ifndef ZEND_PARSE_PARAMS_THROW
# define ZEND_PARSE_PARAMS_THROW 0
#endif

#if HAVE_RSVG

ZEND_BEGIN_ARG_INFO_EX(arginfo_rsvg_convert, 0, 0, 3)
    ZEND_ARG_TYPE_INFO(0, src, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, format, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, bg, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_rsvg_convert_file, 0, 0, 4)
    ZEND_ARG_TYPE_INFO(0, src, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, dest, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, format, IS_STRING, 0)
    ZEND_ARG_TYPE_INFO(0, bg, IS_STRING, 0)
ZEND_END_ARG_INFO()

static const zend_function_entry functions[] = {
    PHP_FE(rsvg_convert, arginfo_rsvg_convert)
    PHP_FE(rsvg_convert_file, arginfo_rsvg_convert_file)
    PHP_FE_END
};

zend_module_entry rsvg_module_entry = {
    STANDARD_MODULE_HEADER,
    PHP_RSVG_EXTNAME,
    functions,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    PHP_RSVG_VERSION,
    STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_RSVG
ZEND_GET_MODULE(rsvg)
#endif

static cairo_status_t cairo_write_to_file (void *ptr, const unsigned char *data, unsigned int length) {
    if (fwrite(data, 1, length, (FILE *) ptr) == length) {
        return CAIRO_STATUS_SUCCESS;
    }

    return CAIRO_STATUS_WRITE_ERROR;
}

static guint32 rsvg_css_parse_color(const char *str) {
    guint32 val = 0;

    int i;
    for (i = 1; str[i]; i++) {
        int hexval;
        if (str[i] >= '0' && str[i] <= '9')
            hexval = str[i] - '0';
        else if (str[i] >= 'A' && str[i] <= 'F')
            hexval = str[i] - 'A' + 10;
        else if (str[i] >= 'a' && str[i] <= 'f')
            hexval = str[i] - 'a' + 10;
        else
            break;
        val = (val << 4) + hexval;
    }
    /* handle #rgb case */
    if (i == 4) {
        val = ((val & 0xf00) << 8) | ((val & 0x0f0) << 4) | (val & 0x00f);
        val |= val << 4;
    }

    val |= 0xff000000U; /* opaque */

    return val;
}

static php_rsvg_status_t rsvg_convert_file_internal(RsvgHandle *src, FILE *dest, zend_string *format, zend_string *bg) {
    RsvgDimensionData dim = {0};
    cairo_surface_t *surface = NULL;
    cairo_t *cr = NULL;
    php_rsvg_status_t result = PHP_RSVG_ERR;

    rsvg_handle_get_dimensions(src, &dim);

    if (!format || !strcmp(ZSTR_VAL(format), "png")) {
        surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                             dim.width, dim.height);
    } else if (!strcmp(ZSTR_VAL(format), "pdf")) {
        surface = cairo_pdf_surface_create_for_stream(cairo_write_to_file, dest,
                                                      dim.width, dim.height);
    } else if (!strcmp(ZSTR_VAL(format), "eps")) {
        surface = cairo_ps_surface_create_for_stream(cairo_write_to_file, dest,
                                                     dim.width, dim.height);
    } else if (!strcmp(ZSTR_VAL(format), "svg")) {
        surface = cairo_svg_surface_create_for_stream(cairo_write_to_file, dest,
                                                      dim.width, dim.height);
    } else {
        return PHP_RSVG_ERR;
    }

    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        goto cleanup;
    }

    cr = cairo_create(surface);
    if (cairo_status(cr) != CAIRO_STATUS_SUCCESS) {
        goto cleanup;
    }

    if (bg && ZSTR_LEN(bg) != 0) {
        guint32 bg_color = rsvg_css_parse_color(ZSTR_VAL(bg));
        cairo_set_source_rgb(
                cr,
                ((bg_color >> 16) & 0xff) / 255.0,
                ((bg_color >> 8) & 0xff) / 255.0,
                ((bg_color >> 0) & 0xff) / 255.0);
        cairo_rectangle(cr, 0, 0, dim.width, dim.height);
        cairo_fill(cr);
    }

    if (!rsvg_handle_render_cairo(src, cr) ||
        cairo_status(cr) != CAIRO_STATUS_SUCCESS) {
        goto cleanup;
    }

    if ((!format || !strcmp(ZSTR_VAL(format), "png")) &&
        cairo_surface_write_to_png_stream(surface, cairo_write_to_file, dest) != CAIRO_STATUS_SUCCESS) {
        goto cleanup;
    }

    result = PHP_RSVG_OK;

cleanup:
    if (cr != NULL) {
        cairo_destroy(cr);
    }
    /* Vector trailers and stream errors may only be emitted at finish time. */
    cairo_surface_finish(surface);
    if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
        result = PHP_RSVG_ERR;
    }
    cairo_surface_destroy(surface);

    return result;
}

PHP_FUNCTION(rsvg_convert) {
    zend_string *src;
    zend_string *format;
    zend_string *bg;
    zend_string *output = NULL;
    GError *error = NULL;
    RsvgHandle *handle = NULL;
    FILE *dest = NULL;
    long size;
    size_t offset = 0;

    ZEND_PARSE_PARAMETERS_START_EX(ZEND_PARSE_PARAMS_THROW, 3, 3)
        Z_PARAM_STR(src)
        Z_PARAM_STR(format)
        Z_PARAM_STR(bg)
    ZEND_PARSE_PARAMETERS_END();

    RETVAL_FALSE;
    rsvg_init();
    rsvg_set_default_dpi(72.0);

    /* Parameter strings are borrowed from PHP; do not retain or release them. */
    handle = rsvg_handle_new_from_data((const guint8 *) ZSTR_VAL(src), ZSTR_LEN(src), &error);
    if (handle == NULL || error != NULL) {
        goto cleanup;
    }

    dest = tmpfile();
    if (dest == NULL || rsvg_convert_file_internal(handle, dest, format, bg) != PHP_RSVG_OK) {
        goto cleanup;
    }

    if (fflush(dest) != 0 || fseek(dest, 0, SEEK_END) != 0) {
        goto cleanup;
    }
    size = ftell(dest);
    if (size <= 0 || (uintmax_t) size > (uintmax_t) ZSTR_MAX_LEN ||
        fseek(dest, 0, SEEK_SET) != 0) {
        goto cleanup;
    }

    output = zend_string_alloc((size_t) size, 0);
    while (offset < (size_t) size) {
        size_t count = fread(ZSTR_VAL(output) + offset, 1, (size_t) size - offset, dest);
        if (count == 0 || ferror(dest)) {
            goto cleanup;
        }
        offset += count;
    }
    ZSTR_VAL(output)[size] = '\0';

    /* fclose consumes the stream even when it reports an error. */
    if (fclose(dest) != 0) {
        dest = NULL;
        goto cleanup;
    }
    dest = NULL;
    RETVAL_STR(output);
    output = NULL;

cleanup:
    if (output != NULL) {
        zend_string_release(output);
    }
    if (dest != NULL) {
        fclose(dest);
    }
    if (handle != NULL) {
        g_object_unref(handle);
    }
    if (error != NULL) {
        g_error_free(error);
    }
    rsvg_term();
}

PHP_FUNCTION(rsvg_convert_file) {
    zend_string *src;
    zend_string *dest;
    zend_string *format;
    zend_string *bg;
    GError *error = NULL;
    RsvgHandle *handle = NULL;
    FILE *dest_file = NULL;
    php_rsvg_status_t result = PHP_RSVG_ERR;

    ZEND_PARSE_PARAMETERS_START_EX(ZEND_PARSE_PARAMS_THROW, 4, 4)
        Z_PARAM_STR(src)
        Z_PARAM_STR(dest)
        Z_PARAM_STR(format)
        Z_PARAM_STR(bg)
    ZEND_PARSE_PARAMETERS_END();

    RETVAL_FALSE;
    /* C file APIs cannot represent embedded NUL bytes in PHP paths. */
    if (memchr(ZSTR_VAL(src), '\0', ZSTR_LEN(src)) != NULL ||
        memchr(ZSTR_VAL(dest), '\0', ZSTR_LEN(dest)) != NULL) {
        return;
    }

    rsvg_init();
    rsvg_set_default_dpi(72.0);

    handle = rsvg_handle_new_from_file(ZSTR_VAL(src), &error);
    if (handle == NULL || error != NULL) {
        goto cleanup;
    }

    dest_file = fopen(ZSTR_VAL(dest), "wb");
    if (dest_file == NULL) {
        goto cleanup;
    }

    result = rsvg_convert_file_internal(handle, dest_file, format, bg);
    if (fflush(dest_file) != 0) {
        result = PHP_RSVG_ERR;
    }
    if (fclose(dest_file) != 0) {
        result = PHP_RSVG_ERR;
    }
    dest_file = NULL;

cleanup:
    if (handle != NULL) {
        g_object_unref(handle);
    }
    if (error != NULL) {
        g_error_free(error);
    }
    rsvg_term();
    RETVAL_BOOL(result == PHP_RSVG_OK);
}

#endif
