cmake_minimum_required(VERSION 3.18.2)

# FIXME: [external] RapidYAML 0.16.0 rewrites JSON keys like "inf" to ".inf"
# even when quoted. Only values can represent non-finite numbers.
set(_path "${SOURCE_DIR}/src/c4/yml/emitter.def.hpp")
file(READ "${_path}" _content)
set(_original "if(json_maybe_write_naninf_(key))
            ;
        else
            json_write_scalar_dquo_(key);")
set(_replacement "json_write_scalar_dquo_(key);")
string(FIND "${_content}" "${_original}" _position)
if(NOT _position EQUAL -1)
    string(REPLACE "${_original}" "${_replacement}" _content "${_content}")
    file(WRITE "${_path}" "${_content}")
elseif(_content MATCHES "json_maybe_write_naninf_[(]key[)]")
    message(FATAL_ERROR "Cannot patch RapidYAML JSON key emission in ${_path}")
endif()
