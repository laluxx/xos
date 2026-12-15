"""Cycle 48: differential and adversarial checks for contextual modalities."""
import os, sys, unittest, itertools, random
from pathlib import Path
sys.path.insert(0,str(Path(__file__).parent))
from cycle48_layered_modal_reference import *

class LayeredModalTests(unittest.TestCase):
    def test_closed_nat(self):
        self.assertEqual(eval_closed(quote((),Plus(Lit(2),Lit(3)))),5)
    def test_quote_does_not_normalise(self):
        q=quote((),Plus(Lit(2),Lit(3)))
        self.assertEqual(head(q),'add')
        self.assertEqual(q.term,Plus(Lit(2),Lit(3)))
    def test_closed_lambda(self):
        f=eval_closed(quote((),Lam(NAT,Plus(Var(0),Lit(1)))))
        self.assertEqual(f(41),42)
    def test_function_type(self):
        self.assertEqual(quote((),Lam(NAT,Var(0))).typ,Arr(NAT,NAT))
    def test_nested_lambda_indices(self):
        f=eval_closed(quote((),Lam(NAT,Lam(NAT,Plus(Var(1),Var(0))))))
        self.assertEqual(f(7)(12),19)
    def test_open_code_environment(self):
        self.assertEqual(eval_code(quote((NAT,NAT),Plus(Var(0),Var(1))),(5,8)),13)
    def test_open_cannot_run_closed(self):
        with self.assertRaises(ModalError):eval_closed(quote((NAT,),Var(0)))
    def test_function_from_open_env(self):
        f=eval_code(quote((NAT,),Lam(NAT,Plus(Var(0),Var(1)))),(8,))
        self.assertEqual(f(5),13)
    def test_wrong_env_length(self):
        with self.assertRaises(ModalError):eval_code(quote((NAT,),Var(0)),())
    def test_wrong_env_type(self):
        with self.assertRaises(ModalError):eval_code(quote((NAT,),Var(0)),(True,))
    def test_reject_negative_nat(self):
        with self.assertRaises(ModalError):quote((),Lit(-1))
    def test_reject_bool_literal(self):
        with self.assertRaises(ModalError):quote((),Lit(True))
    def test_escaped_var(self):
        with self.assertRaises(ModalError):quote((),Var(0))
    def test_negative_var(self):
        with self.assertRaises(ModalError):quote((NAT,),Var(-1))
    def test_bad_application(self):
        with self.assertRaises(ModalError):quote((),App(Lit(1),Lit(2)))
    def test_bad_argument(self):
        with self.assertRaises(ModalError):quote((),App(Lam(NAT,Var(0)),Star()))
    def test_bad_plus(self):
        with self.assertRaises(ModalError):quote((),Plus(Star(),Lit(1)))
    def test_rogue_type(self):
        with self.assertRaises(ModalError):infer(("Nat",),Var(0))
    def test_forged_box(self):
        with self.assertRaises(ModalError):eval_closed(Box((),UNIT,Lit(4)))
    def test_no_arbitrary_expression_as_box(self):
        with self.assertRaises(ModalError):eval_closed(Lit(4))
    def test_lambda_input_type(self):
        f=eval_closed(quote((),Lam(NAT,Var(0))))
        with self.assertRaises(ModalError):f('no')
    def test_renaming_swap_variables(self):
        r=Renaming((NAT,NAT),(NAT,NAT),(1,0))
        t=rename(Plus(Var(0),Lit(9)),r)
        self.assertEqual(t,Plus(Var(1),Lit(9)))
    def test_renaming_refuses_wrong_type(self):
        with self.assertRaises(ModalError):Renaming((UNIT,),(NAT,),(0,))
    def test_renaming_cannot_escape(self):
        with self.assertRaises(ModalError):Renaming((NAT,),(NAT,),(1,))
    def test_binder_renaming_capture_free(self):
        r=Renaming((NAT,UNIT),(NAT,),(1,))
        t=Lam(UNIT,Var(1))
        out=rename(t,r)
        self.assertEqual(out,Lam(UNIT,Var(2)))
        self.assertEqual(eval_code(quote((NAT,UNIT),out),(42,None))(None),42)
    def test_substitution_constant(self):
        sub=Sub((),(NAT,),(Plus(Lit(3),Lit(4)),))
        self.assertEqual(eval_closed(splice(quote((NAT,),Plus(Var(0),Lit(1))),sub)),8)
    def test_substitution_under_lambda(self):
        sub=Sub((),(NAT,),(Lit(42),))
        q=splice(quote((NAT,),Lam(NAT,Plus(Var(1),Var(0)))),sub)
        self.assertEqual(eval_closed(q)(8),50)
        self.assertEqual(q.term,Lam(NAT,Plus(Lit(42),Var(0))))
    def test_substitution_refuses_bad_term(self):
        with self.assertRaises(ModalError):Sub((),(NAT,),(Star(),))
    def test_substitution_arity(self):
        with self.assertRaises(ModalError):Sub((),(NAT,),())
    def test_splice_source_mismatch(self):
        with self.assertRaises(ModalError):splice(quote((NAT,),Var(0)),Sub((),(),()))
    def test_layer1_quote_and_inspect(self):
        self.assertEqual(infer_meta(MInspect(MQuote((),Plus(Lit(1),Lit(2))))),MetaHead())
        self.assertEqual(eval_meta(MInspect(MQuote((),Plus(Lit(1),Lit(2))))),'add')
    def test_layer1_run(self):
        m=MRun(MQuote((),App(Lam(NAT,Plus(Var(0),Lit(1))),Lit(5))),())
        self.assertEqual(infer_meta(m),MetaValue(NAT))
        self.assertEqual(eval_meta(m),6)
    def test_layer1_splice_run(self):
        m=MRun(MSplice(MQuote((NAT,),Plus(Var(0),Lit(2))),Sub((),(NAT,),(Lit(40),))),())
        self.assertEqual(eval_meta(m),42)
    def test_layer1_missing_environment(self):
        with self.assertRaises(ModalError):eval_meta(MRun(MQuote((NAT,),Var(0)),()))
    def test_layer1_reject_direct_raw_term(self):
        with self.assertRaises(ModalError):eval_meta(MRun(Lit(2),()))
    def test_layer1_reject_bad_inspect(self):
        with self.assertRaises(ModalError):infer_meta(MInspect(Lit(1)))
    def test_layer1_unknown_constructor(self):
        with self.assertRaises(ModalError):eval_meta({'trusted':True,'run':'arbitrary'})
    def test_environment_substitution_lemma(self):
        rng=random.Random(48)
        for _ in range(300):
            k=rng.randrange(1,5)
            source=(NAT,)*k
            target=(NAT,)*rng.randrange(0,4)
            ts=tuple(Plus(Lit(rng.randrange(100)),Lit(rng.randrange(100))) for _ in range(k))
            sub=Sub(target,source,ts)
            term=Plus(Var(rng.randrange(k)),Lit(rng.randrange(100)))
            env=tuple(rng.randrange(100) for _ in target)
            lhs=eval_code(splice(quote(source,term),sub),env)
            rhs=eval_code(quote(source,term),interpret_sub(sub,env))
            self.assertEqual(lhs,rhs)
    def test_exhaustive_small_binder_capture(self):
        for n,m in itertools.product(range(4),repeat=2):
            source=(NAT,)*n
            target=(NAT,)*m
            sub=Sub(target,source,tuple(Lit(i+1) for i in range(n)))
            for i in range(n):
                body=Lam(NAT,Plus(Var(i+1),Var(0)))
                code=quote(source,body)
                env=tuple(range(10,10+m))
                self.assertEqual(eval_code(splice(code,sub),env)(7),n-i+7)
    def test_renaming_semantic_preservation(self):
        for k in range(1,5):
            source=(NAT,)*k
            target=source+(UNIT,)
            r=Renaming(target,source,tuple(i+1 for i in range(k)))
            t=Lam(NAT,Plus(Var(k),Var(0)))
            out=rename(t,r)
            left=eval_code(quote(target,out),tuple(range(1,k+1))+(None,))(8)
            right=eval_code(quote(source,t),tuple(range(1,k+1)))(8)
            self.assertEqual(left,right)

if __name__=='__main__':unittest.main()
