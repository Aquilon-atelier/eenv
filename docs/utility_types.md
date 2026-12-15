# Utility Types

Utility types extend the semantics of configuration values by introducing dedicated C++ types.  
Unlike compile-time annotations, utility types are part of the declared C++ type.  

## Available utility types

| Type                  | Description |
| :-------------------- | :---------- |
| `Secret<T>`           | Marks a value as sensitive. The underlying value participates normally in loading and validation but is hidden by formatting and diagnostic utilities. |
| `Range<T, Min, Max>`  | Constrains a value to a compile-time range. Loading fails if the converted value falls outside the specified bounds. |

## Enumerations

A scoped enumeration needs no registration: the value is the name of an enumerator.

```cpp
enum class LogLevel { debug, info, warning };

struct Settings
{
    LogLevel log_level{LogLevel::info};   // LOG_LEVEL=debug
};
```

The case is ignored, an exact match winning. Numeric values are rejected, and the error lists the accepted names. Unscoped enumerations are not supported. A user-provided full specialization of `eenv::Converter` for an enumeration takes precedence.

---

## Secret<T>

`Secret<T>` is intended for sensitive configuration values such as passwords, API keys or access tokens.  

```cpp
struct Settings
{
    eenv::Secret<std::string> storage_account_key;
};
```

The wrapped value behaves like its underlying type during loading and validation, while formatting and diagnostic utilities automatically redact its contents.  

### Errors on secret fields

When the value of a `Secret<T>` field cannot be converted, the error reported by `from_env()` names the field and the expected type, never the value:

```text
settings validation failed (1 error(s)):
  - api_pin: cannot convert secret value to int
```

This also applies to a custom `Converter<T>`: the message of any `std::exception` it throws for a secret field is discarded. `std::bad_alloc` propagates unchanged.

Two cases are outside the library's control. A custom converter must not log the value itself, and it must only throw types derived from `std::exception`.

---

## Range<T, Min, Max>

`Range<T, Min, Max>` constrains a value to a compile-time range.  

```cpp
struct Settings
{
    eenv::Range<int, 1, 50000> batch_size{10000};
};
```

The value is converted to `T` and validated against the specified bounds. Loading fails if the value lies outside the allowed range.  
The default constructor value (`10000` in this example) is used when no value is provided and no other default is specified.  