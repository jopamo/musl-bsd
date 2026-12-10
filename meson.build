project('musl-bsd-native', 'c', version: '0.1.0', meson_version: '>=1.0',
        default_options: ['c_std=c99', 'warning_level=3'])

cc = meson.get_compiler('c')
if host_machine.system() != 'linux' or not meson.can_run_host_binaries()
  error('This first release requires a runnable Linux musl target')
endif
# Setup only: verify the libc in use by the selected compiler, not the build OS.
wrapped = false
if meson.is_cross_build()
  runner = find_program('exe_wrapper', required: false)
  wrapped = runner.found()
endif
identity = cc.run('''
  #define _GNU_SOURCE
  #include <dlfcn.h>
  #include <stdio.h>
  #include <unistd.h>
  int main(void) {
    Dl_info info;
    if (!dladdr(dlsym(RTLD_DEFAULT, "fgetc"), &info) || !info.dli_fname) return 2;
    #ifdef REPORT_LIBC_PATH
    return puts(info.dli_fname) == EOF;
    #else
    execl(info.dli_fname, info.dli_fname, (char *)0);
    return 3;
    #endif
  }''', args: wrapped ? ['-DREPORT_LIBC_PATH'] : [], dependencies: cc.find_library('dl', required: false),
  name: 'identify target libc')
if not identity.compiled()
  error('Cannot build the target libc identity probe')
endif
banner = identity
if wrapped
  # A guest exec does not necessarily go through Meson's emulator.
  path = identity.stdout().strip()
  if identity.returncode() != 0 or not path.startswith('/') or path.contains('\n')
    error('Cannot identify the target libc path through the executable wrapper')
  endif
  banner = run_command(runner, path, check: false)
endif
if banner.returncode() != 1 or not banner.stderr().startswith('musl libc (')
  error('Select a dynamically linking musl C toolchain; target libc not verified')
endif

headers = include_directories('include')
sources = ['src/mb-reader.c', 'src/xsimpleq-cookie.c']
public_headers = ['include/musl-bsd/cdefs.h', 'include/musl-bsd/mb-reader.h', 'include/musl-bsd/queue.h',
                  'include/musl-bsd/tree.h']
# Treat the diagnostics and their shared state as one provider.
other_error = cc.has_header('error.h') or cc.has_function('error') or cc.has_function('error_at_line')
foreach decl : [['unsigned int', 'error_message_count'], ['int', 'error_one_per_line'],
                ['prefix_fn', 'error_print_progname']]
  if not other_error
    other_error = cc.links('typedef void (*prefix_fn)(void); extern ' + ' '.join(decl) + '; void *volatile p = &' + decl[1] +
                           '; int main(void) { return p == 0; }', name: 'target provides ' + decl[1])
  endif
endforeach
if not other_error
  sources += 'src/diagnostic.c'
  public_headers += 'include/musl-bsd/error.h'
endif
if not cc.has_header('readpassphrase.h') and not cc.has_function('readpassphrase')
  sources += 'src/terminal-input.c'
  public_headers += 'include/musl-bsd/readpassphrase.h'
endif
other_obstack = cc.has_header('obstack.h')
foreach fn : ['_obstack_begin', '_obstack_begin_1', '_obstack_newchunk', '_obstack_free',
              '_obstack_memory_used', 'obstack_calculate_object_size', 'obstack_printf', 'obstack_vprintf',
              'xmalloc', 'xmalloc_failed']
  other_obstack = other_obstack or cc.has_function(fn)
endforeach
foreach decl : [['int', 'obstack_exit_failure'], ['handler_fn', 'obstack_alloc_failed_handler']]
  if not other_obstack
    other_obstack = cc.links('typedef void (*handler_fn)(void); extern ' + ' '.join(decl) +
                             '; void *volatile p = &' + decl[1] + '; int main(void) { return p == 0; }',
                             name: 'target provides ' + decl[1])
  endif
endforeach
if not other_obstack
  sources += ['src/obstack-chunks.c', 'src/obstack-print.c', 'src/obstack-default.c',
              'src/obstack-xmalloc.c', 'src/obstack-xmalloc-failed.c']
  public_headers += 'include/musl-bsd/obstack.h'
endif
# Only enable ABIs with a verified six-word syscall boundary.
# Do not shadow an existing (even partial) target pidfd provider.
fd_abi = cc.get_define('__x86_64__') != '' or cc.get_define('__AARCH64EL__') != ''
if fd_abi and cc.get_define('__LP64__') != ''
  libc_pidfd = cc.has_header('sys/pidfd.h')
  foreach fn : ['pidfd_open', 'pidfd_getfd', 'pidfd_send_signal']
    libc_pidfd = libc_pidfd or cc.has_function(fn)
  endforeach
  if not libc_pidfd
    sources += 'src/linux-pidfd.c'
    public_headers += 'include/musl-bsd/pidfd.h'
  endif
  libc_mount_api = false
  foreach fn : ['open_tree', 'move_mount', 'fsopen', 'fsconfig', 'fsmount', 'fspick', 'mount_setattr']
    libc_mount_api = libc_mount_api or cc.has_header_symbol('sys/mount.h', fn, prefix: '#define _GNU_SOURCE 1') or cc.has_function(fn)
  endforeach
  if not libc_mount_api
    sources += 'src/linux-mount.c'
    public_headers += 'include/musl-bsd/mount.h'
  endif
endif
static_library('fts-core', 'src/fts-walk.c', include_directories: headers,
               pic: true, gnu_symbol_visibility: 'hidden', build_by_default: false, install: false)
# Keep the parser core private until the complete interface is available.
static_library('argp-core', ['src/argp-lookup.c', 'src/argp-cursor.c', 'src/argp-groups.c',
                             'src/argp-cli.c', 'src/argp-dispatch.c', 'src/argp-format.c', 'src/argp-synopsis.c', 'src/argp-help-rows.c',
                             'src/argp-settings.c', 'src/argp-report.c', 'src/argp-doc.c', 'src/argp-usage.c'],
               pic: true, gnu_symbol_visibility: 'hidden',
               include_directories: headers, build_by_default: false, install: false)
lib = static_library('musl-bsd-native', sources, include_directories: headers,
                     pic: true, gnu_symbol_visibility: 'hidden', install: true)
install_headers(public_headers, subdir: 'musl-bsd-native/musl-bsd')
import('pkgconfig').generate(lib, subdirs: 'musl-bsd-native',
                             description: 'Native source interfaces for musl programs')
