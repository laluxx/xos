"""Independent symbolic replay plus whole-expression NbE checking.

This does not execute Monad, its Horn solver, closing graph or proof builders.
Generated witnesses come from finite exhaustive search, not the source solver.
"""
from dataclasses import dataclass, fields, is_dataclass, replace
from itertools import product
import random
import unicodedata
import unittest
import scoped_kernel_reference as k
from universe_levels_reference import Zero, Parameter, Successor, Maximum, normal, evaluate
from universe_constraints_reference import Meta, Constraint, Fuel, close, judge, Status

Z=Zero();M=Meta(0)

class Rejected(ValueError):pass

@dataclass(frozen=True)
class Nominal:
    tag:str
    origin:int
    payload:tuple


def nat(n):
    level=Z
    for _ in range(n):level=Successor(level)
    return level


def level_metas(level):
    if isinstance(level,Meta):return {level.identifier}
    if isinstance(level,Successor):return level_metas(level.inner)
    if isinstance(level,Maximum):return level_metas(level.left)|level_metas(level.right)
    return set()


def level_names(level):
    if isinstance(level,Parameter):return {level.name}
    if isinstance(level,Successor):return level_names(level.inner)
    if isinstance(level,Maximum):return level_names(level.left)|level_names(level.right)
    return set()


def level_form(level):
    return nat(level) if type(level) is int else level


def map_levels(tree,action):
    if isinstance(tree,k.Sort):return k.Sort(action(level_form(tree.level)))
    if isinstance(tree,tuple):return tuple(map_levels(x,action) for x in tree)
    if is_dataclass(tree):
        return replace(tree,**{f.name:map_levels(getattr(tree,f.name),action) for f in fields(tree)})
    return tree


def source_metas(tree):
    found=set()
    def observe(level):found.update(level_metas(level));return level
    map_levels(tree,observe)
    return found


def instantiate_rigids(level,arguments):
    if isinstance(level,Zero):return level
    if isinstance(level,Parameter):
        try:return arguments[level.name]
        except KeyError:raise Rejected('unknown rigid parameter') from None
    if isinstance(level,Successor):return Successor(instantiate_rigids(level.inner,arguments))
    if isinstance(level,Maximum):return Maximum(instantiate_rigids(level.left,arguments),
                                               instantiate_rigids(level.right,arguments))
    raise Rejected('unsolved flexible level')


def prepare(arguments,declarations,constraints,source_ctx,term,ty,default=False):
    names=[name for name,_ in arguments];ids=[i for i,_ in declarations]
    if len(names)!=len(set(names)):raise Rejected('duplicate rigid argument')
    for name,value in arguments:
        if not name or unicodedata.normalize('NFC',name)!=name:raise Rejected('invalid rigid name')
        if level_metas(value) or level_names(value):raise Rejected('nonclosed rigid argument')
        evaluate(value,{})
    if len(ids)!=len(set(ids)):raise Rejected('duplicate meta declaration')
    if any(not set(scope)<=set(names) for _,scope in declarations):raise Rejected('undeclared scope')
    constrained=set()
    for request in constraints:
        constrained|=level_metas(request.left)|level_metas(request.right)
        if not (level_names(request.left)|level_names(request.right))<=set(names):
            raise Rejected('constraint rigid scope')
    if not (constrained|source_metas((source_ctx,term,ty)))<=set(ids):raise Rejected('undeclared meta')
    missing=set(ids)-constrained
    if missing and not default:raise Rejected('strict policy has unmentioned metas')
    return tuple(constraints)+tuple(Constraint('<=',Z,Meta(i)) for i in sorted(missing))


def independent_admit(arguments,declarations,constraints,source_ctx,term,ty,proposal,
                      *,default=False,expected=None,fuel=10000):
    if fuel<=0:raise Rejected('budget')
    prepared=prepare(arguments,declarations,constraints,source_ctx,term,ty,default)
    ids=[i for i,_ in proposal]
    if len(ids)!=len(set(ids)) or set(ids)!={i for i,_ in declarations}:
        raise Rejected('assignment domain')
    environment=dict(proposal);scopes=dict(declarations);rigids=dict(arguments)
    # Symbolic support is checked BEFORE evaluating the rigid arguments.
    for i,rhs in proposal:
        if level_metas(rhs):raise Rejected('proposal must already be rigid')
        if not level_names(rhs)<=set(scopes[i]):raise Rejected('escaping meta')
    for request in prepared:
        if judge(request,environment,fuel=fuel).status is not Status.SOLVED:
            raise Rejected('original symbolic constraint')
    def instantiate(level):
        return instantiate_rigids(close(level,environment,Fuel(fuel)),rigids)
    # A second, numeric replay does not rely on the symbolic judge's readback.
    for request in prepared:
        left=evaluate(instantiate(request.left),{});right=evaluate(instantiate(request.right),{})
        if not (left==right if request.kind=='==' else left<=right):raise Rejected('closed constraint')
    ctx=map_levels(source_ctx,instantiate);result=map_levels(term,instantiate);A=map_levels(ty,instantiate)
    if expected is not None and (ctx,result,A)!=expected:raise Rejected('exact endpoints')
    closed_ctx=map_levels(ctx,lambda level:evaluate(level,{}))
    closed_term=map_levels(result,lambda level:evaluate(level,{}))
    closed_type=map_levels(A,lambda level:evaluate(level,{}))
    # The semantic oracle rechecks whole closed expressions, not source receipts.
    k.validate_context(closed_ctx);k.check(closed_ctx,closed_term,closed_type)
    return ctx,result,A


def generated(rng,scope,depth):
    if depth==0:
        if scope and rng.randrange(2):return k.Var(rng.randrange(scope))
        return k.Sort(rng.choice((M,Maximum(M,Parameter('u')),Successor(M))))
    tag=rng.randrange(10)
    g=lambda n:generated(rng,n,depth-1)
    if tag==0:return k.Pi(g(scope),g(scope+1))
    if tag==1:return k.Lam(g(scope),g(scope+1))
    if tag==2:return k.Sigma(g(scope),g(scope+1))
    if tag==3:return k.App(g(scope),g(scope))
    if tag==4:return k.Pair(g(scope),g(scope),g(scope))
    if tag==5:return k.Id(g(scope),g(scope),g(scope))
    if tag==6:return k.J(g(scope),g(scope),g(scope+2),g(scope),g(scope),g(scope))
    if tag==7:return k.Let(g(scope),g(scope),g(scope+1))
    if tag==8:return k.Ann(g(scope),g(scope))
    return k.Snd(g(scope))


class IndependentScopedUniverseExperiments(unittest.TestCase):
    def setUp(self):
        self.decls=((0,()),)
        self.input=(Constraint('<=',Z,M),)
        self.proposal=((0,Z),)

    def admit(self,**overrides):
        values=dict(arguments=(),declarations=self.decls,constraints=self.input,source_ctx=(),
                    term=k.Unit(),ty=k.Sort(M),proposal=self.proposal)
        values.update(overrides)
        return independent_admit(**values)

    def test_actual_closed_typing_is_required(self):
        self.admit()
        with self.assertRaises(k.KernelError):self.admit(term=k.Star())

    def test_predicative_successor_survives_closing(self):
        _,term,ty=self.admit(term=k.Sort(M),ty=k.Sort(Successor(M)),proposal=((0,Successor(Z)),))
        self.assertEqual(term,k.Sort(Successor(Z)))
        self.assertEqual(ty,k.Sort(Successor(Successor(Z))))
        with self.assertRaises(k.KernelError):self.admit(term=k.Sort(M),ty=k.Sort(M))

    def test_source_context_is_closed_in_prefix_order(self):
        ctx,term,ty=self.admit(source_ctx=(k.Sort(M),),term=k.Var(0))
        self.assertEqual((ctx,term,ty),((k.Sort(Z),),k.Var(0),k.Sort(Z)))

    def test_lambda_indices_do_not_move(self):
        lam=k.Lam(k.Sort(M),k.Var(0));ty=k.Pi(k.Sort(M),k.Sort(M))
        _,result,_=self.admit(term=lam,ty=ty)
        self.assertEqual(result,k.Lam(k.Sort(Z),k.Var(0)))

    def test_j_motive_closes_without_a_new_term_binding(self):
        term=k.J(k.Unit(),k.Star(),k.Sort(M),k.Unit(),k.Star(),k.Refl(k.Unit(),k.Star()))
        _,result,_=self.admit(term=term)
        self.assertEqual(result.motive,k.Sort(Z))

    def test_strict_policy_and_visible_defaults_differ(self):
        with self.assertRaises(Rejected):self.admit(constraints=())
        self.admit(constraints=(),default=True)
        prepared=prepare((),self.decls,(),(),k.Unit(),k.Sort(M),True)
        self.assertEqual(prepared,self.input)

    def test_unknown_and_duplicate_meta_declarations_rejected(self):
        with self.assertRaises(Rejected):self.admit(ty=k.Sort(Meta(7)))
        with self.assertRaises(Rejected):self.admit(declarations=((0,()),(0,())))

    def test_unknown_or_nonclosed_rigid_arguments_rejected_even_when_unused(self):
        for arguments in ((('u',M),),(('u',Parameter('v')),),(('u',Z),('u',Z)),(('',Z),)):
            with self.subTest(arguments=arguments),self.assertRaises(Rejected):self.admit(arguments=arguments)

    def test_scope_escape_is_not_hidden_by_equal_numeric_parameters(self):
        args=(('u',Z),('v',Z))
        declarations=((0,('u',)),)
        constraints=(Constraint('<=',Parameter('v'),M),)
        with self.assertRaisesRegex(Rejected,'escaping'):
            self.admit(arguments=args,declarations=declarations,constraints=constraints,
                       proposal=((0,Parameter('v')),))

    def test_allowed_rigid_support_is_instantiated_explicitly(self):
        _,_,ty=self.admit(arguments=(('u',Z),),declarations=((0,('u',)),),
                         constraints=(Constraint('<=',Parameter('u'),M),),proposal=((0,Parameter('u')),))
        self.assertEqual(ty,k.Sort(Z))

    def test_original_symbolic_constraints_are_not_just_numeric_observations(self):
        # These arguments coincide, but u <= v is false for other valuations.
        with self.assertRaisesRegex(Rejected,'symbolic'):
            self.admit(arguments=(('u',Z),('v',Z)),
                       constraints=self.input+(Constraint('<=',Parameter('u'),Parameter('v')),))

    def test_rigid_contradiction_rejected(self):
        with self.assertRaises(Rejected):self.admit(constraints=self.input+(Constraint('<=',Successor(Z),Z),))

    def test_forged_and_unused_extra_assignment_rejected(self):
        with self.assertRaises(Rejected):self.admit(proposal=self.proposal+((1,Z),))
        with self.assertRaises(Rejected):self.admit(proposal=((0,Z),(0,Z)))
        declarations=((0,()),(1,()))
        input=self.input+(Constraint('<=',Z,Meta(1)),)
        first=self.admit(declarations=declarations,constraints=input,proposal=((0,Z),(1,Z)))
        second=self.admit(declarations=declarations,constraints=input,proposal=((1,Z),(0,Z)))
        self.assertEqual(first,second)

    def test_flexible_assignment_cycles_and_dangling_rhs_rejected(self):
        for proposal in (((0,M),),((0,Meta(7)),)):
            with self.subTest(proposal=proposal),self.assertRaises(Rejected):self.admit(proposal=proposal)

    def test_current_ledger_is_replayed_for_an_old_proposal(self):
        stronger=(Constraint('<=',Successor(Z),M),)
        with self.assertRaisesRegex(Rejected,'symbolic'):self.admit(constraints=stronger)

    def test_wrong_exact_context_term_and_type_rejected(self):
        current=self.admit()
        for expected in (((),k.Star(),current[2]),((),current[1],k.Sort(Successor(Z))),
                         ((k.Sort(Z),),current[1],current[2])):
            with self.subTest(expected=expected),self.assertRaises(Rejected):self.admit(expected=expected)

    def test_exact_claims_reject_equal_but_structurally_changed_level_syntax(self):
        raw_type=k.Sort(Maximum(M,Z))
        self.admit(ty=raw_type)
        with self.assertRaisesRegex(Rejected,'exact endpoints'):
            self.admit(ty=raw_type,expected=((),k.Unit(),k.Sort(Z)))

    def test_declared_unused_metas_still_require_complete_validation(self):
        decls=((0,()),(1,()))
        proposal=((0,Z),(1,Z))
        with self.assertRaises(Rejected):self.admit(declarations=decls,proposal=proposal)
        self.admit(declarations=decls,proposal=proposal,default=True)
        with self.assertRaises(Rejected):
            self.admit(declarations=decls,proposal=((0,Z),(1,Meta(1))),default=True)

    def test_numeric_order_does_not_create_cumulativity(self):
        with self.assertRaises(k.KernelError):self.admit(proposal=((0,Successor(Z)),))

    def test_zero_budget_is_not_acceptance(self):
        with self.assertRaises(Rejected):self.admit(fuel=0)

    def test_case_record_constructor_and_projection_metadata_preserved(self):
        source=Nominal('Case',501,(Nominal('Con',502,(k.Sort(M),)),
            k.J(k.Unit(),k.Star(),k.Ann(k.Var(1),k.Sort(M)),k.Unit(),k.Star(),k.Star()),
            ((503,Nominal('Record',504,((505,k.Lam(k.Sort(M),k.Var(0))),))),
             (506,Nominal('Proj',505,(k.Var(0),))))))
        result=map_levels(source,lambda level:instantiate_rigids(close(level,{0:Z},Fuel(100)),{}))
        self.assertEqual(result,map_levels(source,lambda _:Z))
        self.assertFalse(source_metas(result))

    def test_one_thousand_finite_exhaustive_witnesses_reach_closed_typing(self):
        rng=random.Random(119)
        for _ in range(1000):
            lower=rng.randrange(3);offset=rng.randrange(1,3)
            shifted=M
            for _ in range(offset):shifted=Successor(shifted)
            constraints=(Constraint('<=',nat(lower),M),Constraint('<=',shifted,Meta(1)))
            # Independent exhaustive integer search, no graph schedule or Horn solver.
            witness=next((a,b) for a,b in product(range(5),repeat=2) if lower<=a and a+offset<=b)
            declarations=((0,()),(1,()))
            proposal=tuple((i,nat(value)) for i,value in enumerate(witness))
            self.admit(declarations=declarations,constraints=constraints,term=k.Sort(M),
                       ty=k.Sort(Successor(M)),proposal=proposal)
            invalid=((0,nat(witness[0])),(1,nat(witness[1]-1)))
            with self.assertRaises(Rejected):
                self.admit(declarations=declarations,constraints=constraints,term=k.Sort(M),
                           ty=k.Sort(Successor(M)),proposal=invalid)

    def test_one_thousand_level_actions_commute_with_capture_avoiding_instantiation(self):
        rng=random.Random(1191)
        action=lambda level:instantiate_rigids(close(level,{0:Successor(Z)},Fuel(1000)),{'u':Z})
        for _ in range(1000):
            body=generated(rng,3,3);argument=generated(rng,2,2)
            k.require_scoped(body,3);k.require_scoped(argument,2)
            left=map_levels(k.instantiate(body,(argument,)),action)
            right=k.instantiate(map_levels(body,action),(map_levels(argument,action),))
            self.assertEqual(left,right)
            k.require_scoped(left,2)

if __name__=='__main__':unittest.main()
