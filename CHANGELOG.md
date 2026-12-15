# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog
and this project adheres to Semantic Versioning.

## [Unreleased]

## [1.1.0] - 2026-12-15

### Added

- `std::chrono::duration` fields, written with a unit (`250ms`, `2h`).
- Scoped enumerations are read by enumerator name.
- Optional `eenv/env_file.hpp`: `from_env<T>(eenv::EnvFile{path})` reads from a
  file the variables absent from the environment.

### Fixed

- `cmake --install` now installs the headers.
- `eenv::eenv` no longer imposes the project's warning options, `-Werror`
  included, on the projects which use it.

### Changed

- The CMake option enabling ThreadSanitizer is now consistently named
  `EENV_ENABLE_THREAD_SANITIZER`. The build tested another name than the one
  declared, so setting the declared option had no effect.

### Security

- Conversion errors for `Secret<T>` fields no longer include the rejected value.
  The error names the field and the expected type only.

## [1.0.0] - 2026-08-01

### Added

- Initial stable release.
- C++26 static reflection.
- Type-safe environment variable mapping.
- Validation annotations.
- Built-in converters. 
- Comprehensive test suite.
- Stress tests.
- Documentation.
- Examples.

