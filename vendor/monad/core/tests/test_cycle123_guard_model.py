"""Independent named-variable structural-call oracle, not Monad execution.

The oracle accepts a wider grammar than the canonical production guard. It
checks every recursive occurrence, including in annotations, against ORIGINAL
field provenance and complete functional-child application spines. No numeric
size heuristic or test result becomes production proof authority.
"""
import random
import unittest


def var(name):return ('v',name)
def app(f,x):return ('app',f,x)
def lam(name,A,body):return ('lam',name,A,body)
UNIT=('unit',)


def spine(term):
    args=[]
    while term[0]=='app':args.insert(0,term[2]);term=term[1]
    return term,args


def occurs(name,term):
    if term[0]=='v':return term[1]==name
    if term[0] in ('lam','pi'):
        return occurs(name,term[2]) or (term[1]!=name and occurs(name,term[3]))
    return any(occurs(name,x) for x in term[1:] if isinstance(x,tuple))


def guarded(term,recursive,fields,shadowed=frozenset()):
    """fields maps original field names to pointwise function arities.

    A field with arity None is family-free and grants no descent. This model
    receives that classification from its generated signature, not call terms.
    All lambda-bound variables are fresh in positive generated experiments.
    """
    tag=term[0]
    if tag=='v':return term[1]!=recursive or recursive in shadowed
    if tag=='app' and term[1]==var(recursive) and recursive not in shadowed:
        root,args=spine(term[2])
        if root[0]!='v' or root[1] in shadowed:return False
        arity=fields.get(root[1])
        return (arity is not None and len(args)==arity and
                all(not occurs(recursive,a) and guarded(a,recursive,fields,shadowed) for a in args))
    if tag in ('lam','pi'):
        return (guarded(term[2],recursive,fields,shadowed) and
                guarded(term[3],recursive,fields,shadowed|{term[1]}))
    return all(guarded(x,recursive,fields,shadowed) for x in term[1:] if isinstance(x,tuple))


def hypothesis(recursive,field,arity,arguments=()):
    if arity==0:
        child=var(field)
        for a in arguments:child=app(child,var(a))
        return app(var(recursive),child)
    name='point'+str(len(arguments))
    return lam(name,UNIT,hypothesis(recursive,field,arity-1,arguments+(name,)))


class NamedStructuralOracle(unittest.TestCase):
    def test_direct_original_child(self):
        self.assertTrue(guarded(app(var('r'),var('child')),'r',{'child':0}))
    def test_original_functional_child(self):
        self.assertTrue(guarded(hypothesis('r','children',2),'r',{'children':2}))
    def test_unapplied_function_field_is_not_a_child(self):
        self.assertFalse(guarded(app(var('r'),var('children')),'r',{'children':1}))
    def test_foreign_same_typed_variable_rejects(self):
        self.assertFalse(guarded(app(var('r'),var('foreign')),'r',{'child':0}))
    def test_original_parent_rejects(self):
        self.assertFalse(guarded(app(var('r'),var('parent')),'r',{'child':0}))
    def test_reconstructed_parent_rejects(self):
        self.assertFalse(guarded(app(var('r'),('con',var('child'))),'r',{'child':0}))
    def test_family_free_field_grants_no_descent(self):
        self.assertFalse(guarded(app(var('r'),var('payload')),'r',{'payload':None}))
    def test_recursive_function_cannot_escape(self):
        self.assertFalse(guarded(app(var('method'),var('r')),'r',{'child':0}))
    def test_good_call_does_not_hide_bad_call(self):
        self.assertFalse(guarded(('pair',app(var('r'),var('child')),app(var('r'),var('parent'))),
                                 'r',{'child':0}))
    def test_call_inside_functional_argument_rejects(self):
        term=app(var('r'),app(var('children'),app(var('r'),var('child'))))
        self.assertFalse(guarded(term,'r',{'children':1,'child':0}))
    def test_original_field_name_shadowed_by_local_binder_grants_no_descent(self):
        self.assertFalse(guarded(lam('child',UNIT,app(var('r'),var('child'))),'r',{'child':0}))
    def test_recursive_local_name_shadowing_is_binding_aware(self):
        self.assertTrue(guarded(lam('r',UNIT,var('r')),'r',{'child':0}))
    def test_all_annotation_and_term_positions_are_scanned(self):
        bad=app(var('r'),var('parent'))
        # Every slot of the original nonbinding forms, plus protected binder domains.
        slots={'pair':3,'equal':3,'refl':2,'j':6,'ascribe':2,'con':2,
               'record':2,'proj':1,'case':3,'first':1,'second':1,'let':3}
        for tag,width in slots.items():
            for position in range(width):
                xs=[UNIT]*width;xs[position]=bad
                with self.subTest(tag=tag,position=position):
                    self.assertFalse(guarded((tag,*xs),'r',{'child':0}))
        self.assertFalse(guarded(lam('x',bad,UNIT),'r',{'child':0}))
    def test_one_thousand_generated_pointwise_calls_and_foreign_mutations(self):
        rng=random.Random(123)
        for trial in range(1000):
            arity=rng.randrange(5);field='original'+str(trial)
            term=hypothesis('r',field,arity)
            self.assertTrue(guarded(term,'r',{field:arity}))
            self.assertFalse(guarded(term,'r',{'foreign'+str(trial):arity}))
            self.assertFalse(guarded(term,'r',{field:arity+1}))
            self.assertFalse(guarded(('ascribe',term,app(var('r'),var('parent'))),'r',{field:arity}))

if __name__=='__main__':unittest.main()
