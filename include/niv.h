/* niv.h - Nova package manager.
 *
 * Usage:
 *   niv init                 # create nova.json in current dir
 *   niv install <pkg>        # install from GitHub (pkg = "user/repo")
 *   niv install <url>        # install from a supported Git URL
 *   niv list                 # list installed packages
 *   niv remove <pkg>         # uninstall a package
 *
 * Packages are downloaded to ./nova_pkg/<name>/ so that Nova's
 *   import "name";
 * finds them with no server needed.
 */
#ifndef NOVA_NIV_H
#define NOVA_NIV_H

int niv_main(int argc, char **argv);

#endif /* NOVA_NIV_H */
