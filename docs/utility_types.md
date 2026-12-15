# Utility Types

Utility types extend the semantics of configuration values by introducing dedicated C++ types.  
Unlike compile-time annotations, utility types are part of the declared C++ type.  

## Available utility types

| Type                  | Description |
| :-------------------- | :---------- |
| `Secret<T>`           | Marks a value as sensitive. The underlying value participates normally in loading and validation but is hidden by formatting and diagnostic utilities. |
| `Range<T, Min, Max>`  | Constrains a value to a compile-time range. Loading fails if the converted value falls outside the specified bounds. |

## Durations

A field of type `std::chrono::duration` (`std::chrono::milliseconds`, `std::chrono::seconds`, ...) is written in the environment as a number followed by a unit, with nothing in between.

```cpp
struct Settings
{
    std::chrono::milliseconds timeout{250};   // used when TIMEOUT is not set
};
```

```text
TIMEOUT=2s       ->  timeout == 2000 ms
TIMEOUT=500ms    ->  timeout == 500 ms
(not set)        ->  timeout == 250 ms
```

The unit says what the number means, whatever the type of the field: `2s` is two seconds even if the field counts milliseconds.

| Unit | Meaning |
| :--- | :------ |
| `ns` `us` `ms` | nanoseconds, microseconds, milliseconds |
| `s` `min` `h` `d` | seconds, minutes, hours, days |

The unit is mandatory, even for zero (`0s`), and written in lower case. Several units in one value, such as `1h30min`, are not accepted: write `90min`.

The value must convert exactly to the type of the field. Nothing is rounded, so some values are rejected:

| Value read by a `std::chrono::milliseconds` field | Result |
| :------------------------------------------------ | :----- |
| `2s` | 2000 ms |
| `2000us` | 2 ms |
| `30` | error: missing unit |
| `1500us` | error: would lose precision (1.5 ms) |
| `1.5s` | error: invalid number |

A decimal number is only accepted by a floating-point field, such as `std::chrono::duration<double>` (`1.5s` gives 1.5). A value too large for the type of the field is also an error.

A variable written as a bare number by another program, such as systemd's `WATCHDOG_USEC`, cannot be read as a duration: read it as an integer. `Range` does not accept durations.

---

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