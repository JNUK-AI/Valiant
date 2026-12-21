package ValiantAbiSpec {
    doc /* Declarative C++23 ABI enum values and layout constants for Vanguard checks. */

    part def TargetTypeAbiSpec {
        doc /* Integer discriminators matching C++ enum class TargetType. */
        attribute Executable : ScalarValues::Integer = 0;
        attribute StaticLibrary : ScalarValues::Integer = 1;
        attribute SharedLibrary : ScalarValues::Integer = 2;
    }

    part def LinkVisibilityAbiSpec {
        doc /* Integer discriminators matching C++ enum class VisibilityScope. */
        attribute Private : ScalarValues::Integer = 0;
        attribute Public : ScalarValues::Integer = 1;
    }

    part def ValiantConstantsAbiSpec {
        doc /* Compile-time constants for initial source locations and v1 limits. */
        attribute kInitialLine : ScalarValues::Integer = 1;
        attribute kInitialColumn : ScalarValues::Integer = 1;
        attribute kInitialOffset : ScalarValues::Integer = 0;
        attribute kSupportedCommandCount : ScalarValues::Integer = 6;
        attribute kSupportedSourceExtCount : ScalarValues::Integer = 2;
    }

    part def AbiSpecAssembly {
        doc /* Assembly wiring all declarative ABI specification parts. */
        part targetTypeSpec : TargetTypeAbiSpec;
        part visibilitySpec : LinkVisibilityAbiSpec;
        part constantsSpec : ValiantConstantsAbiSpec;
    }

    part abiAssembly : AbiSpecAssembly;
}
