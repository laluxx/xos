import QtQuick
import QtTest
import "../../components/SurfaceActions.js" as Actions
import "../../components/LauncherContext.js" as Context
import "../../components/UniversalSearch.js" as Universal

TestCase {
    name: "SurfaceActionsNativePolicy"
    function test_dock_identity() {
        const windows = [{address:"0x1",title:"A"},{address:"0x2",title:"B"}]
        const item = {key:"a.desktop",id:"a.desktop",windows:windows,running:true}
        const rows = Actions.dockRows(item)
        const close = Actions.exact(rows,"close")
        verify(close.destructive)
        item.windows = windows.slice().reverse()
        compare(Actions.confirmationKey(Actions.exact(Actions.dockRows(item),"close")),Actions.confirmationKey(close))
        compare(Actions.restore(Actions.dockRows(item),"window:0x2"),0)
    }
    function test_private_source() {
        const entry = {id:1,time:2}
        const key = Actions.notificationKey(entry)
        const row = {kind:"notification",id:key,name:"Private"}
        compare(Universal.collect({notifications:[row]},Universal.parse("Private"),[]).length,0)
        compare(Universal.collect({notifications:[row]},Universal.parse("notif: Private"),[]).length,1)
        compare(Context.actions(row,false).length,2)
        verify(Actions.notificationTarget([entry,{id:1,time:2}],key) === null)
    }
}
