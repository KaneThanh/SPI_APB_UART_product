# Targets from the v2.2 SS/max post-route reports. Check the driver and
# output net before applying each ECO because synthesis can renumber cells.
source $::env(SCRIPTS_DIR)/openroad/common/io.tcl
read_current_odb
set block [ord::get_db_block]
switch -- $::env(DESIGN_NAME) {
    tt_um_hust_apb_uart {
        set targets {
            {fanout15 buf X net15}
            {fanout20 buf X net20}
            {fanout38 buf X net38}
            {_0977_ a2111oi Y _0437_}
        }
    }
    apb_uart {
        set targets {
            {fanout95 buf X net95}
            {fanout118 buf X net118}
        }
    }
    default { error "Missing slew ECO targets for $::env(DESIGN_NAME)" }
}

foreach target $targets {
    lassign $target name function pin net
    set inst [$block findInst $name]
    set base sky130_fd_sc_hd__${function}
    if {$inst eq "NULL" || [[$inst getMaster] getName] ne "${base}_1" ||
        [[[$inst findITerm $pin] getNet] getName] ne $net} {
        error "Slew ECO target changed: verify $name/$pin on $net against current STA"
    }
    set master [[ord::get_db] findMaster ${base}_2]
    if {$master eq "NULL" || ![$inst swapMaster $master]} {
        error "Failed to upsize $name to ${base}_2"
    }
    puts "\[INFO\] Upsized $name on $net to ${base}_2"
}

source $::env(SCRIPTS_DIR)/openroad/common/dpl.tcl
source $::env(SCRIPTS_DIR)/openroad/common/grt.tcl
write_views
