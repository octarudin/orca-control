idf_component_register(
    SRCS
        "daikin64_r040.c"
        "daikin_arc480a33.c"
        "general_arje6.c"
        "panasonic_ac216.c"
        "panasonic_ac32.c"
        "sharp_rg10b.c"
        "ac_protocol_profiles.c"
    INCLUDE_DIRS "."
    REQUIRES common)
