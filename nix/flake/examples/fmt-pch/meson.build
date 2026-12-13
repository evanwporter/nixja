project('hello', 'cpp',
  default_options: ['cpp_std=c++23']
)

fmt = dependency('fmt', required: true)

executable('hello', 'main.cpp',
  dependencies: fmt,
  cpp_pch: 'include/pch.hpp'
)
