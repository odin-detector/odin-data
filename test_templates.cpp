#include <vector>
#include <iostream>

template<template<typename G> class TT> struct X {
//   using type = decltype(TT);
};
template<typename T> class C {
	public:
	C* a; // OK: same as “C<T>* a;”
	//C<char> b; // OK
	// X<C> c; 
	X<C> d; // OK: C without a template argument list denotes the template C
	// OK: 
	// X<::C>; // ::C is not the injected class name and therefore always
	// denotes the template
};

int c;

template<typename T>
class Shell {
	public:
		template<int N>
		class In {
			public:
				template<int M>
				class Deep {
					public:
						virtual void f() {
							std::cout << "f()\n";
						}
				};
		};
};

template<typename T, int N>
class Weird {
	public:
		void case1 (typename Shell<T>::template In<N>::template Deep<N>* p) {
			// p->template Deep<N>::f(); // inhibit virtual call
			p->f();
		}
		void case2 (typename Shell<T>::template In<N>::template Deep<N>& p) {
			// p. Shell<T>::template In<N>::template Deep<N>::f(); // inhibit virtual call
			p. std::decay<decltype(p)>::type::f();
		}
};

class Test {
	public:
		explicit Test(int a) {
			std::cout << 'i';
		}
		Test(double b) {
			std::cout << 'b';
		}

};


void tfunc(Test c) {

}

// X<C> hello;
int main() {
 	// C<char> c{};
	// // c.d.hey();
	// Weird<float, 52> wi;
	// Shell<float>::In<52>::Deep<52> obj{};
	// wi.case1(&obj);
	// wi.case2(obj);
	Test c1{5};
	Test k = 8;
	tfunc(9);
}
