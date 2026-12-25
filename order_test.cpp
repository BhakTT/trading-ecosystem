#include "Order_Book.h"
#include <initializer_list>
#include <stdexcept>
#include <sstream>
#include <iostream>

using B = Order_Book;
constexpr Side Buy = Side::Buy, Sell = Side::Sell;
Order order(int id, Side side, int price, int qty) { return {id,price,qty,side,Cancel::No}; }
Trade_Outcome submit(B& b, Order o) { return b.place_order(&o); }
void check(bool ok, const char* msg) { if (!ok) throw std::runtime_error(msg); }
void trades(const Trade_Outcome& r, std::initializer_list<Trade_info> expected) {
    auto p = std::get_if<std::vector<Trade_info>>(&r);
    check(p != nullptr,"expected trade vector");
    check(p->size()==expected.size(),"wrong trade count");
    size_t i=0;
    for(const auto& e:expected) { const auto& a=(*p)[i++];
        check(a.buy_id==e.buy_id && a.sell_id==e.sell_id && a.price==e.price && a.quantity==e.quantity,"wrong trade fields or execution order"); }
}
void book(const B& b, std::initializer_list<Order> expected) {
    auto s=b.get_order_book_snapshot(); check(s.size()==expected.size(),"wrong book size");
    size_t i=0; for(const auto& e:expected) { const auto& a=s[i++];
        check(a.order_id==e.order_id && a.side==e.side && a.price==e.price && a.quantity==e.quantity && a.cancel==e.cancel,"wrong book fields or priority"); }
}
void add(B& b, Order o) { trades(submit(b,o),{}); }
void error(const Trade_Outcome& r,int id) { auto p=std::get_if<Error_info>(&r); check(p && p->order_id==id && !p->message.empty(),"expected error report with ID and message"); }
Trade_Outcome cancel(B& b,int id) { return submit(b,{id,0,0,static_cast<Side>(255),Cancel::Yes}); }
void cancelled(B& b,int id,int qty) { auto r=cancel(b,id); auto p=std::get_if<Cancel_info>(&r); check(p && p->order_id==id && p->quantity==qty,"wrong cancellation report"); }
int main() {
    int passed=0, failed=0;
    auto test=[&](const char* name, auto fn) {
        std::ostringstream captured; auto* old=std::cout.rdbuf(captured.rdbuf());
        try { fn(); std::cout.rdbuf(old); ++passed; std::cout<<"PASS: "<<name<<'\n'; }
        catch(const std::exception& e) { std::cout.rdbuf(old); ++failed; std::cerr<<"FAIL: "<<name<<": "<<e.what()<<'\n'; }
        catch(...) { std::cout.rdbuf(old); ++failed; std::cerr<<"FAIL: "<<name<<": unknown exception\n"; }
    };
    test("empty and non-crossing book",[]{ B b; book(b,{}); add(b,order(1,Buy,90,10)); add(b,order(2,Sell,100,20)); book(b,{order(1,Buy,90,10),order(2,Sell,100,20)}); });
    test("buy price and time priority",[]{ B b; add(b,order(1,Buy,90,10)); add(b,order(2,Buy,100,20)); add(b,order(3,Buy,100,30)); book(b,{order(2,Buy,100,20),order(3,Buy,100,30),order(1,Buy,90,10)}); trades(submit(b,order(4,Sell,90,55)),{{2,4,100,20},{3,4,100,30},{1,4,90,5}}); book(b,{order(1,Buy,90,5)}); });
    test("sell price and time priority",[]{ B b; add(b,order(1,Sell,110,10)); add(b,order(2,Sell,100,20)); add(b,order(3,Sell,100,30)); book(b,{order(2,Sell,100,20),order(3,Sell,100,30),order(1,Sell,110,10)}); trades(submit(b,order(4,Buy,110,55)),{{4,2,100,20},{4,3,100,30},{4,1,110,5}}); book(b,{order(1,Sell,110,5)}); });
    test("exact fill incoming buy",[]{ B b; add(b,order(1,Sell,100,20)); trades(submit(b,order(2,Buy,105,20)),{{2,1,100,20}}); book(b,{}); error(cancel(b,1),1); error(cancel(b,2),2); });
    test("exact fill incoming sell",[]{ B b; add(b,order(1,Buy,100,20)); trades(submit(b,order(2,Sell,95,20)),{{1,2,100,20}}); book(b,{}); });
    test("partial resting fill preserves time priority",[]{ B b; add(b,order(1,Sell,100,40)); add(b,order(2,Sell,100,30)); trades(submit(b,order(3,Buy,105,50)),{{3,1,100,40},{3,2,100,10}}); book(b,{order(2,Sell,100,20)}); add(b,order(4,Sell,100,10)); trades(submit(b,order(5,Buy,100,21)),{{5,2,100,20},{5,4,100,1}}); book(b,{order(4,Sell,100,9)}); });
    test("buy residual stops at incompatible price",[]{ B b; add(b,order(1,Sell,100,10)); add(b,order(2,Sell,110,20)); trades(submit(b,order(3,Buy,105,30)),{{3,1,100,10}}); book(b,{order(3,Buy,105,20),order(2,Sell,110,20)}); cancelled(b,3,20); });
    test("sell residual stops at incompatible price",[]{ B b; add(b,order(1,Buy,100,10)); add(b,order(2,Buy,90,20)); trades(submit(b,order(3,Sell,95,30)),{{1,3,100,10}}); book(b,{order(2,Buy,90,20),order(3,Sell,95,20)}); });
    test("residual when opposite book exhausted",[]{ B b; add(b,order(1,Sell,100,10)); trades(submit(b,order(2,Buy,100,30)),{{2,1,100,10}}); book(b,{order(2,Buy,100,20)}); trades(submit(b,order(3,Sell,100,30)),{{2,3,100,20}}); book(b,{order(3,Sell,100,10)}); });
    test("cancel non-top buy and sell",[]{ B b; add(b,order(1,Buy,90,10)); add(b,order(2,Buy,95,20)); add(b,order(3,Buy,95,30)); add(b,order(4,Sell,110,40)); add(b,order(5,Sell,105,50)); cancelled(b,3,30); cancelled(b,4,40); book(b,{order(2,Buy,95,20),order(1,Buy,90,10),order(5,Sell,105,50)}); cancelled(b,2,20); cancelled(b,5,50); book(b,{order(1,Buy,90,10)}); error(cancel(b,3),3); error(cancel(b,999),999); });
    test("cancel partially filled order",[]{ B b; add(b,order(1,Buy,100,50)); trades(submit(b,order(2,Sell,100,15)),{{1,2,100,15}}); cancelled(b,1,35); book(b,{}); });
    test("invalid fields leave book unchanged",[]{ B b; add(b,order(1,Buy,90,10)); for(auto o:{order(2,Buy,0,10),order(2,Buy,-1,10),order(2,Buy,100,0),order(2,Buy,100,-1),order(2,static_cast<Side>(2),100,10),Order{2,100,10,Buy,static_cast<Cancel>(2)}}) { error(submit(b,o),2); book(b,{order(1,Buy,90,10)}); } add(b,order(2,Buy,95,10)); });
    test("duplicate and older IDs including completed orders",[]{ B b; add(b,order(2,Buy,100,10)); error(submit(b,order(2,Buy,100,10)),2); error(submit(b,order(1,Buy,100,10)),1); trades(submit(b,order(3,Sell,100,10)),{{2,3,100,10}}); error(submit(b,order(3,Buy,100,10)),3); error(submit(b,order(2,Buy,100,10)),2); add(b,order(4,Buy,100,10)); cancelled(b,4,10); error(submit(b,order(4,Buy,100,10)),4); book(b,{}); });
    test("snapshot independent and repeatable",[]{ B b; add(b,order(1,Buy,90,10)); add(b,order(2,Sell,100,20)); auto s=b.get_order_book_snapshot(); s[0].quantity=999; s.clear(); book(b,{order(1,Buy,90,10),order(2,Sell,100,20)}); book(b,{order(1,Buy,90,10),order(2,Sell,100,20)}); });
    std::cout<<"\n"<<passed<<" passed, "<<failed<<" failed\n"; return failed?1:0;
}
