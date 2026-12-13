This is a stupidly simple package manager implementation written in C. It allows the user
to install packages from recipe files similar to pacman's PKGBUILD scripts:

```sh
name=hello
version=2.9
source=https://ftp.gnu.org/gnu/$name/$name-$version.tar.gz
sha256=e6b77f81f7cf7daefad4a9f5b65de6cae9c3f13b8cfbaea8cb53bb5ea5460d73

prepare() {
    cd $name-$version
}

install() {
    ./configure --prefix=/$HOME/.local/pkger
    make install
}

cleanup() {
    make clean
}

uninstall() {
    make uninstall
}
```

This project has no practical use, but was the first one in a while which I actually had
fun working on. Therefore, I decided to put it here.

Currently supported operations are:
 - Installing from a recipe file
 - Removing a package using a recipe file
