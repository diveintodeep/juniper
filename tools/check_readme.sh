#!/bin/sh
# The README repeats, by hand, some of what --help says: a table of options
# and a table of keys. This checks that every option and every key named in
# the first column of those tables is one that --help knows, so that a
# renamed or removed one does not stay in the README.
# Usage: tools/check_readme.sh   (run from the repository; needs ./juniper)
help=$(./juniper --config /dev/null --help)
options=$(printf '%s\n' "$help" | sed -n '/^Options:/,/^$/p' | grep -o '^  --[a-z-]*' | tr -d ' ')
keys=$(printf '%s\n' "$help" | sed -n '/^Keys and mouse:/,$p' | cut -c3-16 | tr -s ' ,/' '\n')
failures=0
# The first column of the rows of a table, whatever is in backticks there.
named=$(grep '^| ' README.md | cut -d'|' -f2 | grep -o '`[^`]*`' | tr -d '`' | cut -d' ' -f1 | sort -u)
for name in $named; do
    case $name in
    --*) printf '%s\n' "$options" | grep -qx -- "$name" || { echo "FAIL README names the option $name, which --help does not"; failures=1; } ;;
    ?) printf '%s\n' "$keys" | grep -qxF -- "$name" || { echo "FAIL README names the key $name, which --help does not"; failures=1; } ;;
    esac
done
[ $failures = 0 ] && echo "readme: all checks passed"
exit $failures
