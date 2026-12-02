# C++ rules for resource-constrained embedded systems

Apply these rules to all C++ code. Each rule links to its rationale and
examples; open the linked section when a rule applies to the change and the
one-line statement isn't enough. Refer to rules by ID in reviews and commit
messages.

Defaults: C++23, GCC 13+ or Clang 19+, CMake, no heap, no exceptions,
no RTTI, ETL for fixed-capacity containers and delegates.

These restrictions are for production firmware. Host-side tests and
development tools may use the heap, exceptions and other facilities they
need; the firmware code they exercise still follows the rules.

## Build

- [BLD-01](guidelines/build.md#bld-01-pin-the-language-standard-and-fail-the-build-if-the-compiler-cant-provide-it) Pin the language standard and fail the build if the compiler can't provide it
- [BLD-02](guidelines/build.md#bld-02-disable-exceptions-rtti-and-thread-safe-statics) Disable exceptions, RTTI and thread-safe statics
- [BLD-03](guidelines/build.md#bld-03-build-with--wall--wextra) Build with `-Wall -Wextra`
- [BLD-04](guidelines/build.md#bld-04-put-each-function-and-object-in-its-own-section-and-garbage-collect-unused-sections-at-link-time) Put each function and object in its own section and garbage-collect unused sections at link time
- [BLD-05](guidelines/build.md#bld-05-enable-lto-in-release-builds-measure-the-saving-and-test-the-lto-image-as-shipped) Enable LTO in release builds; measure the saving and test the LTO image as shipped
- [BLD-06](guidelines/build.md#bld-06-produce-a-map-file-and-a-size-report-on-every-build) Produce a map file and a size report on every build
- [BLD-07](guidelines/build.md#bld-07-use-a-minimal-c-library-and-opt-in-to-float-formatting-explicitly) Use a minimal C library, and opt in to float formatting explicitly
- [BLD-08](guidelines/build.md#bld-08-export-compile_commandsjson-and-run-clang-tidy-against-it) Export `compile_commands.json` and run clang-tidy against it

## Memory

- [MEM-01](guidelines/memory.md#mem-01-no-dynamic-allocation) No dynamic allocation
- [MEM-02](guidelines/memory.md#mem-02-use-fixed-capacity-containers-with-capacity-as-a-template-parameter-or-constexpr) Use fixed-capacity containers, with capacity as a template parameter or `constexpr`
- [MEM-03](guidelines/memory.md#mem-03-make-heap-use-a-link-error) Make heap use a link error
- [MEM-04](guidelines/memory.md#mem-04-if-a-standard-container-is-unavoidable-back-it-with-stdpmr-over-a-static-buffer) If a standard container is unavoidable, back it with `std::pmr` over a static buffer
- [MEM-05](guidelines/memory.md#mem-05-enable-bounds-checks-on-fixed-capacity-containers-etl_check_push_pop-and-handle-the-full-case) Enable bounds checks on fixed-capacity containers (`ETL_CHECK_PUSH_POP`) and handle the full case
- [MEM-06](guidelines/memory.md#mem-06-pass-buffers-as-stdspan-not-as-a-pointer-and-a-length) Pass buffers as `std::span`, not as a pointer and a length
- [MEM-07](guidelines/memory.md#mem-07-no-stdfunction-use-a-function-pointer-a-template-parameter-or-etldelegate) No `std::function`; use a function pointer, a template parameter or `etl::delegate`
- [MEM-08](guidelines/memory.md#mem-08-bind-non-owning-callables-etldelegate-only-to-objects-that-outlive-them) Bind non-owning callables (`etl::delegate`) only to objects that outlive them
- [MEM-09](guidelines/memory.md#mem-09-dont-let-a-non-owning-view-pointer-or-reference-outlive-the-object-it-refers-to) Don't let a non-owning view, pointer or reference outlive the object it refers to

## Error handling

- [ERR-01](guidelines/errors.md#err-01-do-not-throw) Do not throw
- [ERR-02](guidelines/errors.md#err-02-return-stdexpectedt-e-for-failures-the-caller-acts-on-with-e-a-scoped-enum-class) Return `std::expected<T, E>` for failures the caller acts on, with `E` a scoped `enum class`
- [ERR-03](guidelines/errors.md#err-03-return-stdoptionalt-when-absence-is-the-only-information) Return `std::optional<T>` when absence is the only information
- [ERR-04](guidelines/errors.md#err-04-assert-preconditions-fail-stop-log-the-location-halt) Assert preconditions: fail-stop, log the location, halt
- [ERR-05](guidelines/errors.md#err-05-install-a-terminate-handler-that-logs-and-halts) Install a terminate handler that logs and halts
- [ERR-06](guidelines/errors.md#err-06-mark-results-that-must-be-checked-nodiscard-and-check-them) Mark results that must be checked `[[nodiscard]]`, and check them
- [ERR-07](guidelines/errors.md#err-07-never-discard-status-codes-from-underlying-c-apis) Never discard status codes from underlying C APIs
- [ERR-08](guidelines/errors.md#err-08-treat-at-as-a-fail-stop-bounds-check-not-a-recoverable-error) Treat `.at()` as a fail-stop bounds check, not a recoverable error

## Types

- [TYP-01](guidelines/types.md#typ-01-wrap-quantities-in-strong-types-with-explicit-constructors) Wrap quantities in strong types with `explicit` constructors
- [TYP-02](guidelines/types.md#typ-02-use-a-tagged-unit-template-and-define-only-cross-unit-operations-that-are-physically-valid) Use a tagged unit template, and define only cross-unit operations that are physically valid
- [TYP-03](guidelines/types.md#typ-03-write-unit-constants-as-user-defined-literals-with-range-checks) Write unit constants as user-defined literals with range checks
- [TYP-04](guidelines/types.md#typ-04-use-enum-class-specify-the-underlying-type-only-when-size-or-representation-matters) Use `enum class`; specify the underlying type only when size or representation matters
- [TYP-05](guidelines/types.md#typ-05-no-implicit-narrowing-check-the-range-before-a-static_cast-and-pin-size-assumptions-with-static_assert) No implicit narrowing: check the range before a `static_cast`, and pin size assumptions with `static_assert`
- [TYP-06](guidelines/types.md#typ-06-no-type-punning-through-reinterpret_cast-use-stdmemcpy-or-stdbit_cast) No type punning through `reinterpret_cast`; use `std::memcpy` or `std::bit_cast`
- [TYP-07](guidelines/types.md#typ-07-use-fixed-width-integers-and-stdsize_t-for-sizes-and-indices) Use fixed-width integers, and `std::size_t` for sizes and indices
- [TYP-08](guidelines/types.md#typ-08-initialize-every-member-either-at-its-declaration-or-in-the-constructors-member-initializer-list) Initialize every member, either at its declaration or in the constructor's member initializer list

## Compile-time computation

- [CT-01](guidelines/compile-time.md#ct-01-use-constexpr-constants-not-define) Use `constexpr` constants, not `#define`
- [CT-02](guidelines/compile-time.md#ct-02-validate-constant-inputs-at-compile-time-with-a-constexpr-constructor-and-static_assert) Validate constant inputs at compile time with a `constexpr` constructor and `static_assert`
- [CT-03](guidelines/compile-time.md#ct-03-generate-lookup-tables-at-compile-time) Generate lookup tables at compile time
- [CT-04](guidelines/compile-time.md#ct-04-check-template-parameter-values-with-static_assert-and-a-message) Check template parameter values with `static_assert` and a message
- [CT-05](guidelines/compile-time.md#ct-05-dont-rely-on-compiler-extensions-in-constant-expressions) Don't rely on compiler extensions in constant expressions

## Templates

- [TPL-01](guidelines/templates.md#tpl-01-write-generic-code-as-templates-not-macros-or-void) Write generic code as templates, not macros or `void*`
- [TPL-02](guidelines/templates.md#tpl-02-constrain-templates-with-named-concepts-rather-than-enable_if) Constrain templates with named concepts rather than `enable_if`
- [TPL-03](guidelines/templates.md#tpl-03-use-if-constexpr-for-branches-that-depend-on-a-type) Use `if constexpr` for branches that depend on a type
- [TPL-04](guidelines/templates.md#tpl-04-use-static-polymorphism-when-the-type-is-fixed-at-build-time) Use static polymorphism when the type is fixed at build time
- [TPL-05](guidelines/templates.md#tpl-05-use-fold-expressions-for-compile-time-fan-out) Use fold expressions for compile-time fan-out
- [TPL-06](guidelines/templates.md#tpl-06-measure-the-code-size-cost-of-template-instantiations) Measure the code-size cost of template instantiations

## Classes

- [CLS-01](guidelines/classes.md#cls-01-use-virtual-interfaces-for-runtime-substitution-and-test-fakes-keep-them-small-with-a-protected-non-virtual-destructor) Use virtual interfaces for runtime substitution and test fakes; keep them small, with a protected non-virtual destructor
- [CLS-02](guidelines/classes.md#cls-02-mark-every-override-override) Mark every override `override`
- [CLS-03](guidelines/classes.md#cls-03-inject-dependencies-by-reference-through-the-constructor) Inject dependencies by reference through the constructor
- [CLS-04](guidelines/classes.md#cls-04-follow-the-rule-of-zero-a-class-that-owns-a-resource-declares-or-deletes-all-five-special-member-functions) Follow the rule of zero; a class that owns a resource declares or deletes all five special member functions

## Hardware access

- [HW-01](guidelines/hardware.md#hw-01-model-each-register-as-a-type-address-access-policy-width) Model each register as a type: address, access policy, width
- [HW-02](guidelines/hardware.md#hw-02-model-each-register-field-as-a-type-position-mask-enumerated-values) Model each register field as a type: position, mask, enumerated values
- [HW-03](guidelines/hardware.md#hw-03-write-fields-only-through-a-constrained-setfield) Write fields only through a constrained `set<Field>()`
- [HW-04](guidelines/hardware.md#hw-04-clear-write-0write-1-to-clear-flags-by-writing-the-mask-never-read-modify-write) Clear write-0/write-1-to-clear flags by writing the mask, never read-modify-write
- [HW-05](guidelines/hardware.md#hw-05-put-per-instance-facts-in-a-traits-type-and-write-the-driver-once-as-a-template-over-it) Put per-instance facts in a traits type, and write the driver once as a template over it
- [HW-06](guidelines/hardware.md#hw-06-make-application-code-depend-on-driver-interfaces-not-implementations) Make application code depend on driver interfaces, not implementations

## C interop

- [CI-01](guidelines/c-interop.md#ci-01-confine-each-c-api-to-one-c-wrapper-code-outside-the-wrapper-doesnt-include-the-c-header) Confine each C API to one C++ wrapper; code outside the wrapper doesn't include the C header
- [CI-02](guidelines/c-interop.md#ci-02-make-a-wrapper-non-movable-when-the-c-library-tracks-objects-by-address-see-cls-04) Make a wrapper non-movable when the C library tracks objects by address (see CLS-04)
- [CI-03](guidelines/c-interop.md#ci-03-expose-stdspan-wrappers-over-pointer-and-length-c-apis) Expose `std::span` wrappers over pointer-and-length C APIs
- [CI-04](guidelines/c-interop.md#ci-04-use-const_cast-only-at-the-c-call-with-a-comment) Use `const_cast` only at the C call, with a comment
- [CI-05](guidelines/c-interop.md#ci-05-declare-c-callable-symbols-extern-c) Declare C-callable symbols `extern "C"`

## Concurrency

- [CON-01](guidelines/concurrency.md#con-01-keep-interrupt-handlers-short-set-a-flag-or-enqueue-then-return) Keep interrupt handlers short: set a flag or enqueue, then return
- [CON-02](guidelines/concurrency.md#con-02-share-data-through-a-lock-free-stdatomic-or-inside-a-critical-section-volatile-is-for-memory-mapped-io-only) Share data through a lock-free `std::atomic` or inside a critical section; `volatile` is for memory-mapped I/O only
- [CON-03](guidelines/concurrency.md#con-03-implement-critical-sections-as-raii-guards-that-save-and-restore-the-interrupt-state) Implement critical sections as RAII guards that save and restore the interrupt state
- [CON-04](guidelines/concurrency.md#con-04-do-check-then-act-inside-a-single-critical-section) Do check-then-act inside a single critical section
- [CON-05](guidelines/concurrency.md#con-05-do-no-work-inside-a-critical-section-beyond-the-shared-access) Do no work inside a critical section beyond the shared access
- [CON-06](guidelines/concurrency.md#con-06-no-dynamically-initialized-function-local-statics-in-code-reachable-from-interrupt-context) No dynamically initialized function-local statics in code reachable from interrupt context
- [CON-07](guidelines/concurrency.md#con-07-bound-stack-usage-check-it-with--fstack-usage-on-the-shipped-build-and-use-no-recursion-in-interrupt-context) Bound stack usage, check it with `-fstack-usage` on the shipped build, and use no recursion in interrupt context

## Patterns

- [PAT-01](guidelines/patterns.md#pat-01-prefer-compile-time-composition-when-the-participants-are-fixed-at-build-time) Prefer compile-time composition when the participants are fixed at build time
- [PAT-02](guidelines/patterns.md#pat-02-schedule-super-loop-work-with-a-fixed-capacity-priority-sequencer) Schedule super-loop work with a fixed-capacity priority sequencer
- [PAT-03](guidelines/patterns.md#pat-03-observer-a-fixed-capacity-runtime-registry-or-a-variadic-compile-time-publisher) Observer: a fixed-capacity runtime registry, or a variadic compile-time publisher
- [PAT-04](guidelines/patterns.md#pat-04-state-machines-enum-class--switch-when-small-the-state-pattern-when-states-carry-behavior-a-transition-table-when-large) State machines: `enum class` + `switch` when small, the state pattern when states carry behavior, a transition table when large
- [PAT-05](guidelines/patterns.md#pat-05-keep-algorithms-hardware-independent-and-test-them-on-the-host-with-fakes) Keep algorithms hardware-independent and test them on the host with fakes
- [PAT-06](guidelines/patterns.md#pat-06-prefer-standard-algorithms-over-hand-written-loops) Prefer standard algorithms over hand-written loops

## Style

- [STY-01](guidelines/style.md#sty-01-name-everything-lower_case-except-camelcase-template-parameters-and-concepts-private-members-end-in-_-constexpr-variables-start-with-c_) Name everything `lower_case`, except `CamelCase` template parameters and concepts; private members end in `_`, `constexpr` variables start with `c_`
- [STY-02](guidelines/style.md#sty-02-format-with-the-provided-clang-format) Format with the provided `.clang-format`
- [STY-03](guidelines/style.md#sty-03-pass-the-provided-clang-tidy) Pass the provided `.clang-tidy`
- [STY-04](guidelines/style.md#sty-04-order-includes-standard-third-party-project) Order includes: standard, third-party, project
