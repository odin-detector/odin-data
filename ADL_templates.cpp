namespace N {
    class X {
    // ...
    };
    // public:
    template<int I> void select(X*){

    }
    // };
}
void g (N::X* xp) {
    // select<3>(xp); // ERROR: no ADL!
}

void func(int a);

template <typename K>
struct Dummy {
    void dum_func(){
        ::func(1);
    }
    
};

int main() {
    N::X* xptr;
    g(xptr);
    ::func();
}

void func(int a = 0) {

}
