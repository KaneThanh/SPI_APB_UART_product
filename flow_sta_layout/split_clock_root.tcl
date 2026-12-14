# Split the single-clock Sky130A root into spatially grouped branches.
source $::env(SCRIPTS_DIR)/openroad/common/io.tcl
read_current_odb

set block [ord::get_db_block]
set clock_port $::env(CLOCK_PORT)
set root [$block findInst clkbuf_0_${clock_port}]
if {$root eq "NULL"} {
    error "Clock root buffer clkbuf_0_${clock_port} was not found after CTS"
}

set root_net [[$root findITerm X] getNet]
set loads {}
set x_coords {}
set y_coords {}
foreach pin [$root_net getITerms] {
    if {[$pin getIoType] ne "INPUT"} {
        continue
    }
    lassign [[$pin getInst] getLocation] x y
    lappend loads [list $x $y $pin]
    lappend x_coords $x
    lappend y_coords $y
}

set count [llength $loads]
set limit $::env(MAX_FANOUT_CONSTRAINT)
if {$count > $limit} {
    # Group nearby buffers by sorting along the longest axis of the loads.
    lassign [lsort -integer $x_coords] min_x
    lassign [lsort -integer $y_coords] min_y
    set max_x [lindex [lsort -integer $x_coords] end]
    set max_y [lindex [lsort -integer $y_coords] end]
    set axis [expr {($max_x - $min_x) >= ($max_y - $min_y) ? 0 : 1}]
    set loads [lsort -integer -index $axis $loads]
    set branches [expr {int(ceil($count / double($limit)))}]
    if {$branches > $limit} {
        error "Clock root fanout $count requires more than one additional level"
    }

    for {set i 0} {$i < $branches} {incr i} {
        set first [expr {$i * $count / $branches}]
        set last [expr {($i + 1) * $count / $branches - 1}]
        set group [lrange $loads $first $last]
        set name clock_root_branch_${clock_port}_${i}
        set net [odb::dbNet_create $block ${name}_net]
        $net setSigType CLOCK
        set ndr [$root_net getNonDefaultRule]
        if {$ndr ne "NULL"} {
            $net setNonDefaultRule $ndr
        }
        set buffer [odb::dbInst_create $block [$root getMaster] $name]
        lassign [lindex $loads [expr {($first + $last) / 2}]] x y
        $buffer setLocation $x $y
        $buffer setPlacementStatus PLACED
        odb::dbITerm_connect [$buffer findITerm A] $root_net
        odb::dbITerm_connect [$buffer findITerm X] $net
        foreach load $group {
            set pin [lindex $load 2]
            odb::dbITerm_disconnect $pin
            odb::dbITerm_connect $pin $net
        }
        puts "\[INFO\] $name drives [llength $group] loads"
    }
    global_connect
    source $::env(SCRIPTS_DIR)/openroad/common/dpl.tcl
    puts "\[INFO\] Clock root fanout changed from $count to $branches"
}

write_views
