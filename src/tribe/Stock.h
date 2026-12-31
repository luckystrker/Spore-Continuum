#pragma once
namespace village {
// Keep both villages consistent even when an engine refuses an operation or
// accepts only part of it. Balances are always read back after writing them.
enum class StockResult {Applied, Refused, CheckFailed};
constexpr int MaxFood=9999;

template<class Tribe,class Change>
StockResult adjust(Tribe* t,int amount,Change apply){
    if(!t || !amount || amount>150 || amount< -150)return StockResult::Refused;
    int before=t->GetTotalFood();
    if(before<0 || before>MaxFood || before+amount<0 || before+amount>MaxFood)return StockResult::Refused;
    apply(t,amount);
    int now=t->GetTotalFood();
    if(now==before+amount)return StockResult::Applied;
    if(now==before)return StockResult::Refused;
    if(now<0 || now>MaxFood || now-before>150 || before-now>150)return StockResult::CheckFailed;
    apply(t,before-now);
    return t->GetTotalFood()==before?StockResult::Refused:StockResult::CheckFailed;
}

template<class Tribe,class Change>
StockResult transfer(Tribe* from,Tribe* to,int amount,Change apply){
    if(!from || !to || from==to || amount<1 || amount>150)return StockResult::Refused;
    int total=to->GetTotalFood();
    if(total<0 || total>MaxFood-amount)return StockResult::Refused;
    auto debit=adjust(from,-amount,apply);
    if(debit!=StockResult::Applied)return debit;
    auto credit=adjust(to,amount,apply);
    if(credit==StockResult::Applied)return credit;
    auto undo=adjust(from,amount,apply);
    return undo==StockResult::Applied?credit:StockResult::CheckFailed;
}
}
