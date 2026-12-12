# Cache is private to one controller invocation and its /run directory.
# No persisted receipt or environment variable can bypass a new full check.
startup_hash_cache=
hash() (
    [ -f "$1" ] && [ ! -L "$1" ] || return 1
    before=$(stat -Lc '%d:%i:%s:%y:%z:%f:%u:%g' "$1") || return 1
    if [ -n "$startup_hash_cache" ]; then
        key=$(printf '%s' "$1" | sha256sum | cut -d ' ' -f 1) || return 1
        receipt="$startup_hash_cache/$key"
        if [ -f "$receipt" ] && [ ! -L "$receipt" ]; then
            { IFS= read -r identity; IFS= read -r digest; } < "$receipt" || return 1
            if [ "$identity" = "$before" ]; then
                printf 'HIT %s\n' "$1" >> "$startup_hash_cache/trace"
                printf '%s\n' "$digest"; return 0
            fi
        fi
    fi
    digest=$(sha256sum "$1" | cut -d ' ' -f 1) || return 1
    [ "$(stat -Lc '%d:%i:%s:%y:%z:%f:%u:%g' "$1")" = "$before" ] || return 1
    if [ -n "$startup_hash_cache" ]; then
        printf '%s\n%s\n' "$before" "$digest" > "$receipt.next" || return 1
        mv -f "$receipt.next" "$receipt" || return 1
        printf 'FULL %s\n' "$1" >> "$startup_hash_cache/trace"
    fi
    printf '%s\n' "$digest"
)
