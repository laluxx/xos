import QtQuick
import QtTest
import "../../components/TerminalSession.js" as Session
Item {
    TestCase {
        name: "TerminalSessionPolicy"
        function test_request_scope() {
            const old=Session.ticket(0,1)
            verify(Session.matches(old,1,{request:1},true,false))
            verify(!Session.matches(old,2,{request:1},true,false))
            verify(!Session.matches(old,1,{request:1},false,false))
            verify(!Session.matches(old,1,{request:1},true,true))
        }
        function test_validated_payload() {
            compare(Session.name("  Build  "),"Build")
            compare(Session.name("bad\nname"),"")
            verify(Session.directory("/tmp/path with spaces"))
            verify(!Session.directory("/bad\0path"))
            verify(Session.transcript({text:"abc",truncated:false}))
            verify(!Session.transcript({text:"x".repeat(262145),truncated:false}))
        }
    }
}
