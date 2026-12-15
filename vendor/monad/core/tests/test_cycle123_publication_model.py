"""Independent prefix-checked recursor packages using the existing NbE model.

Packages have explicit admitted inventories; method/type proofs precede the
fresh global. The neutral global used for type checking does not execute a
Monad recursion rule. Semantic execution is a separate well-founded tree fold.
"""
from dataclasses import dataclass, fields
import unittest
import scoped_kernel_reference as k
from test_cycle120_definition_model import World, Entry, Global as G, declare, checked
from test_cycle121_formation_model import admit
from test_cycle122_recursor_model import TREE, ANSWER, check_methods, Leaf, Branch, full_fold

@dataclass(frozen=True)
class State:
    world:World=World()
    owners:tuple=()
    packages:tuple=()

@dataclass(frozen=True)
class Package:
    prefix:State
    origin:int
    family:object
    motive:object
    methods:tuple
    transparent:bool


def add_family(state,family):
    return State(admit(state.world,family),state.owners+(family,),state.packages)


def quotable(world,term):
    if isinstance(term,G):return world.lookup(term.origin)[1].kind!='constructor'
    return all(quotable(world,getattr(term,f.name)) for f in fields(term)
               if hasattr(getattr(term,f.name),'__dataclass_fields__'))


def publish(state,origin,family_id,motive,methods,transparent=True):
    if origin in state.world.reserved:raise ValueError('occupied key')
    owner=next((f for f in state.owners if f.origin==family_id),None)
    if owner is None:raise ValueError('no original admitted owner')
    # Mandatory checking against the predecessor; the new global is absent.
    goals=check_methods(state.world,owner,motive,methods)
    ty=k.Pi(G(family_id),motive)
    if not quotable(state.world,ty) or any(not quotable(state.world,t)
        for t in goals+tuple(t for _,t in methods)):
        raise ValueError('unsupported stored proof fragment')
    package=Package(state,origin,owner,motive,tuple(methods),transparent)
    # This neutral entry models declared-type availability, not an evaluator.
    world=declare(state.world,Entry(origin,ty,kind='guarded'))
    return State(world,state.owners,state.packages+(package,))


def delta(state,origin,input=None,target=None):
    package=next(p for p in state.packages if p.origin==origin)
    if not package.transparent:raise ValueError('opaque')
    if not isinstance(input,G):raise ValueError('constructor argument required')
    _,entry=state.world.lookup(input.origin)
    if entry.kind!='constructor':raise ValueError('constructor argument required')
    checked(state.world,input,G(package.family.origin))
    expected=('app',('step',package.family.origin,package.motive,package.methods,
                     ('global',origin)),input)
    if target is not None and target!=expected:raise ValueError('forged target')
    return expected


METHODS=((22,k.Star()),(23,k.Lam(k.Pi(k.Unit(),G(20)),
    k.Lam(k.Pi(k.Unit(),k.Unit()),k.App(k.Var(0),k.Star())))))

class PublicationExperiments(unittest.TestCase):
    def setUp(self):self.prefix=add_family(State(),TREE)
    def test_publication_retains_exact_predecessor_and_original_inventory(self):
        result=publish(self.prefix,100,20,k.Unit(),METHODS)
        package=result.packages[0]
        self.assertIs(package.prefix,self.prefix)
        self.assertIs(package.family,TREE)
        self.assertEqual(len(self.prefix.world.entries)+1,len(result.world.entries))
    def test_published_application_has_exact_original_type(self):
        result=publish(self.prefix,100,20,k.Unit(),METHODS)
        checked(result.world,k.App(G(100),G(22)),k.Unit())
    def test_delta_retains_actual_method_recipe_and_self_identifier(self):
        result=publish(self.prefix,100,20,k.Unit(),METHODS)
        self.assertEqual(delta(result,100,G(22)),('app',('step',20,k.Unit(),METHODS,('global',100)),G(22)))
    def test_opaque_recursion_is_typed_but_has_no_delta(self):
        result=publish(self.prefix,100,20,k.Unit(),METHODS,False)
        checked(result.world,G(100),k.Pi(G(20),k.Unit()))
        with self.assertRaises(ValueError):delta(result,100,G(22))
    def test_every_original_nominal_role_is_reserved(self):
        for key in (20,21,22,23):
            with self.subTest(key=key),self.assertRaises(ValueError):
                publish(self.prefix,key,20,k.Unit(),METHODS)
    def test_self_named_prefix_method_rejects_before_publication(self):
        with self.assertRaises(ValueError):publish(self.prefix,100,20,k.Unit(),((22,G(100)),METHODS[1]))
        self.assertFalse(self.prefix.packages)
        self.assertNotIn(100,self.prefix.world.reserved)
    def test_missing_extra_reordered_and_duplicate_methods_reject(self):
        for methods in (METHODS[:1],METHODS+METHODS[:1],METHODS[::-1],(METHODS[0],METHODS[0])):
            with self.subTest(methods=methods),self.assertRaises(ValueError):
                publish(self.prefix,100,20,k.Unit(),methods)
    def test_unknown_or_foreign_family_rejects(self):
        with self.assertRaises(ValueError):publish(self.prefix,100,999,k.Unit(),METHODS)
    def test_well_typed_unquotable_native_constructor_method_rejects(self):
        prefix=add_family(self.prefix,ANSWER)
        methods=((22,G(4)),(23,k.Lam(k.Pi(k.Unit(),G(20)),
            k.Lam(k.Pi(k.Unit(),G(1)),k.App(k.Var(0),k.Star())))))
        check_methods(prefix.world,TREE,G(1),methods)
        with self.assertRaisesRegex(ValueError,'unsupported stored proof'):
            publish(prefix,100,20,G(1),methods)
    def test_neutral_input_and_unrestricted_delta_reject(self):
        result=publish(self.prefix,100,20,k.Unit(),METHODS)
        for input in (None,G(100),k.Var(0)):
            with self.subTest(input=input),self.assertRaises(ValueError):delta(result,100,input)
    def test_wrong_original_family_and_forged_target_reject(self):
        result=publish(add_family(self.prefix,ANSWER),100,20,k.Unit(),METHODS)
        with self.assertRaises(k.KernelError):delta(result,100,G(4))
        with self.assertRaises(ValueError):delta(result,100,G(22),('forged',))
    def test_guarded_semantic_fold_needs_no_seed_or_fixed_depth(self):
        # A separate semantic reference, not delta evaluation of object syntax.
        tree=Branch((Branch((Leaf(),Leaf())),Leaf()))
        self.assertEqual(full_fold(1,lambda children,ih,n:1+sum(ih(i) for i in range(n)),tree),5)

if __name__=='__main__':unittest.main()
