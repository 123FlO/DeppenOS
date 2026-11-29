# MiniOS: bauen und in QEMU starten, Bildschirm über VNC :0 ansehen.
#
# Dauerhaft installieren:
#   source scripts/bootrun.fish
#   funcsave bootrun
#
# Oder von Hand nach ~/.config/fish/functions/bootrun.fish kopieren.
#
# Aufruf:
#   bootrun                 # boot/boot.asm + kernel/ + linker.ld -> build/os.img
#   bootrun boot/other.asm  # eigenen Bootsektor verwenden
function bootrun --description 'MiniOS bauen und in QEMU per VNC starten'
    set -l root (git rev-parse --show-toplevel 2>/dev/null)
    if test -z "$root"
        echo "bootrun: bitte innerhalb des MiniOS-Projekts ausführen" >&2
        return 1
    end

    pushd $root >/dev/null; or return 1
    mkdir -p build

    if set -q argv[1]
        # Eigenen Bootloader bauen, make darf build/boot.bin nicht überschreiben.
        echo "bootrun: baue $argv[1] als Bootsektor"
        nasm -f bin $argv[1] -o build/boot.bin
        or begin; popd >/dev/null; return 1; end
        make build/kernel.bin >/dev/null
        or begin; popd >/dev/null; return 1; end
        cat build/boot.bin build/kernel.bin > build/os.img
        or begin; popd >/dev/null; return 1; end
    else
        make >/dev/null
        or begin; popd >/dev/null; return 1; end
    end

    echo "bootrun: starte build/os.img ($(stat -c %s build/os.img) Bytes)"

    qemu-system-x86_64 -drive format=raw,file=build/os.img -vnc :0 &
    set -l qpid $last_pid
    sleep 1

    vncviewer localhost:5900
    kill $qpid 2>/dev/null

    popd >/dev/null
end
