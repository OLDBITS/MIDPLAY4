# build_ciel.tcl - compila no CIEL_Expert-Turbo, HD real, pasta \MIDPLAY4\V2B. env: SRC, WRAP, OUT, EXPORT
set throttle off
set ::o [file normalize $::env(OUT)]
file mkdir $::o
set ::f [open $::o/screen.log w]
proc done {why} {
    puts $::f "=== $why"; puts $::f [get_screen]
    foreach x $::env(EXPORT) { if {[catch {diskmanipulator export hda1 $::o $x} e]} { puts $::f "EXP $x $e" } }
    close $::f; exit
}
if {[catch {
    diskmanipulator chdir hda1 /MIDPLAY4
    catch {diskmanipulator mkdir hda1 V2B}
    diskmanipulator chdir hda1 /MIDPLAY4/V2B
    foreach x $::env(EXPORT) { catch {diskmanipulator delete hda1 $x} }
    foreach x [glob -directory [file normalize $::env(SRC)] *.*] {
        set n [file tail $x]
        if {[file isdirectory $x] || ![regexp {^[^.]{1,8}(\.[^.]{0,3})?$} $n]} continue
        catch {diskmanipulator delete hda1 $n}
        diskmanipulator import hda1 $x
    }
    catch {diskmanipulator delete hda1 ZZBUILD.BAT}
    diskmanipulator import hda1 [file normalize $::env(WRAP)]
} e]} { done "ERR $e" }
set ::t0 [machine_info time]
proc snap {} {
    if {[regexp -line {^FIM-OK\s*$} [get_screen]]} { done ok }
    if {[machine_info time] - $::t0 > 7000} { done timeout }
    after time 2 snap
}
reset
after time 35 {type_via_keybuf "mode 80\rcd midplay4\rcd v2b\rZZBUILD\r"}
after time 70 snap
