#pragma once

#include <ibus.h>

G_BEGIN_DECLS

// IBus tạo một instance cho mỗi input context của client. Tên theo quy ước
// GObject vì G_DEFINE_TYPE sinh ra định nghĩa của hàm này.
// NOLINTNEXTLINE(readability-identifier-naming)
GType areca_ibus_engine_get_type(void);

G_END_DECLS
